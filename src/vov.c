// VCFG in-game overlay renderer (see vov.h). Layout follows the approved in-game menu design.
#include "vov.h"
#include "vov_fonts.h"

// Palette: 0 transparent, 1..7 solid colours, 16.. text blends (16 coverage levels per fg/bg pair).
enum { C_NONE, C_CREAM, C_INK, C_YELLOW, C_RED, C_BLUE, C_GREY, C_SEL, C_N };
static const uint32_t k_rgb[C_N] = { 0, 0xefeee8, 0x0b0b0b, 0xf5d23a, 0xf2502e, 0x4f86e6, 0x8c8a82, 0xe2e0d6 };

typedef struct { uint8_t *pix; uint32_t *pal; unsigned w, h; int npairs; uint8_t pf[15], pb[15]; } Canvas;

static uint8_t *g_mem;
static size_t g_buf_sz = VOV_BUF_SZ;   // bytes per buffer
static unsigned g_nbuf = VOV_NBUF, g_max_h = VOV_MAX_H;
static int g_cur;                 // buffer drawn last
static uint32_t g_hash[VOV_NBUF]; // content hash per buffer (0 = empty)
static uint32_t g_used[VOV_NBUF]; // pick() tick of the last use per buffer (least recently used is redrawn)
static uint32_t g_tick;

static void bset(void *d, int v, size_t n) { uint8_t *p = (uint8_t *)d; while (n--) *p++ = (uint8_t)v; }
static size_t slen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }

// Scanout buffers are BGRA in memory and osd8 maps byte 0 to component 0, so each entry is stored as B, G, R, A.
// ---- HDR10 output (scanout 0x88740000: BT.2020 primaries, PQ): palette colours are re-encoded on the CPU ----
static int g_hdr;
static float vf_log2(float x)          // x > 0; ~1e-4 accuracy is plenty for 8-bit palette entries
{
    union { float f; uint32_t u; } v = { x };
    float e = (float)((int)((v.u >> 23) & 255) - 127);
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;                        // mantissa in [1, 2)
    float m = v.f, t = (m - 1.0f) / (m + 1.0f), t2 = t * t;
    return e + 2.8853900817779268f * t * (1.0f + t2 * (0.33333333f + t2 * (0.2f + t2 * (0.14285714f + t2 * 0.11111111f))));
}
static float vf_exp2(float x)
{
    if (x < -126.0f) return 0.0f;
    if (x > 127.0f) x = 127.0f;
    int i = (int)x; if ((float)i > x) i--;
    float f = x - (float)i, p = 1.0f, term = 1.0f;
    for (int k = 1; k < 9; k++) { term *= f * 0.69314718f / (float)k; p += term; }
    union { float f; uint32_t u; } v; v.u = (uint32_t)(i + 127) << 23;
    return p * v.f;
}
static float vf_pow(float b, float e) { return b <= 0.0f ? 0.0f : vf_exp2(e * vf_log2(b)); }
static float srgb_to_lin(float c) { return c <= 0.04045f ? c / 12.92f : vf_pow((c + 0.055f) / 1.055f, 2.4f); }
static float pq_encode(float nits)
{
    float y = vf_pow(nits / 10000.0f, 0.1593017578125f);
    return vf_pow((0.8359375f + 18.8515625f * y) / (1.0f + 18.6875f * y), 78.84375f);
}
static uint32_t to_hdr(uint32_t rgb)   // sRGB (BT.709) -> BT.2020 linear, UI white at 203 nits -> PQ
{
    float r = srgb_to_lin((float)(rgb >> 16 & 255) / 255.0f), g = srgb_to_lin((float)(rgb >> 8 & 255) / 255.0f),
          b = srgb_to_lin((float)(rgb & 255) / 255.0f);
    float o[3] = { 0.6274f * r + 0.3293f * g + 0.0433f * b, 0.0691f * r + 0.9195f * g + 0.0114f * b,
                   0.0164f * r + 0.0880f * g + 0.8956f * b };
    uint32_t out = 0;
    for (int k = 0; k < 3; k++) {
        float v = pq_encode(o[k] * 203.0f) * 255.0f + 0.5f;
        unsigned u = v < 0.0f ? 0u : v > 255.0f ? 255u : (unsigned)v;
        out |= u << (16 - 8 * k);
    }
    return out;
}
void vov_set_hdr(int on) { g_hdr = on; for (unsigned i = 0; i < VOV_NBUF; i++) g_hash[i] = 0; }   // redraw with the other encoding

static uint32_t pack(uint32_t rgb, unsigned a) { return ((g_hdr ? to_hdr(rgb) : rgb) & 0xFFFFFFu) | (uint32_t)a << 24; }

static uint32_t mix(uint32_t a, uint32_t b, unsigned t) // t 0..15
{
    uint32_t r = 0;
    for (int s = 0; s < 24; s += 8) {
        unsigned x = a >> s & 255, y = b >> s & 255;
        r |= ((x * (15 - t) + y * t + 7) / 15) << s;
    }
    return r;
}

// Drawing happens in CPU memory (g_scratch); vov_commit then writes only the bytes that differ into the GPU buffer,
// each straight to its final value. The GPU may be reading that buffer (one buffer on small memory), and it never
// sees a half-drawn state (a row filled but its text not drawn yet).
static uint32_t g_scratch_pal[256];
static uint8_t g_scratch_pix[VOV_W * VOV_MAX_H];
static void canvas_begin(Canvas *c, int buf, unsigned w, unsigned h)
{
    (void)buf;
    c->pal = g_scratch_pal; c->pix = g_scratch_pix; c->w = w; c->h = h; c->npairs = 0;
    bset(c->pal, 0, VOV_PAL_SZ);
    for (int i = 1; i < C_N; i++) c->pal[i] = pack(k_rgb[i], 255);
    bset(c->pix, C_NONE, (size_t)w * h);
}
static void vov_commit(const Canvas *c, int buf)
{
    uint8_t *base = g_mem + (size_t)buf * g_buf_sz;
    volatile uint32_t *pal = (volatile uint32_t *)base;
    for (int i = 0; i < 256; i++) if (pal[i] != c->pal[i]) pal[i] = c->pal[i];
    volatile uint64_t *d = (volatile uint64_t *)(base + VOV_PAL_SZ);
    const uint64_t *s = (const uint64_t *)c->pix;
    size_t n = ((size_t)c->w * c->h + 7) / 8;
    for (size_t i = 0; i < n; i++) if (d[i] != s[i]) d[i] = s[i];
}

static int pair(Canvas *c, int fg, int bg)
{
    for (int i = 0; i < c->npairs; i++) if (c->pf[i] == fg && c->pb[i] == bg) return i;
    if (c->npairs == 15) return 0;
    int i = c->npairs++; c->pf[i] = (uint8_t)fg; c->pb[i] = (uint8_t)bg;
    for (unsigned t = 0; t < 16; t++) c->pal[16 + i * 16 + t] = pack(mix(k_rgb[bg], k_rgb[fg], t), 255);
    return i;
}

static void rect(Canvas *c, int x, int y, int w, int h, int col)
{
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > (int)c->w) w = (int)c->w - x;
    if (y + h > (int)c->h) h = (int)c->h - y;
    for (int j = 0; j < h; j++) bset(c->pix + (size_t)(y + j) * c->w + x, col, (size_t)(w > 0 ? w : 0));
}

static void frame(Canvas *c, int x, int y, int w, int h, int t, int col)
{
    rect(c, x, y, w, t, col); rect(c, x, y + h - t, w, t, col); rect(c, x, y, t, h, col); rect(c, x + w - t, y, t, h, col);
}

// Cuts rounded corners out of the rectangle [x, x+w) x [y, y+h) (the area outside the radius becomes transparent).
static void round_corners(Canvas *c, int x, int y, int w, int h, int r)
{
    for (int j = 0; j < r; j++) for (int i = 0; i < r; i++) {
        int dx = r - i, dy = r - j;
        if (dx * dx + dy * dy <= r * r) continue;
        int xs[2] = { x + i, x + w - 1 - i }, ys[2] = { y + j, y + h - 1 - j };
        for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++)
            if (xs[a] >= 0 && ys[b] >= 0 && xs[a] < (int)c->w && ys[b] < (int)c->h) c->pix[(size_t)ys[b] * c->w + xs[a]] = C_NONE;
    }
}

static const VovGlyph *glyph(const VovFont *f, int cp)
{
    for (int i = 0; i < f->n; i++) if (f->g[i].cp == cp) return &f->g[i];
    return 0;
}

static int next_cp(const char **ps)
{
    const uint8_t *s = (const uint8_t *)*ps;
    int cp = *s;
    if (!cp) return 0;
    s++;
    if (cp >= 0xF0) {
        if (!s[0] || !s[1] || !s[2]) { *ps = (const char *)s; return 0xFFFD; }
        cp = (cp & 7) << 18 | (s[0] & 63) << 12 | (s[1] & 63) << 6 | (s[2] & 63); s += 3;
    } else if (cp >= 0xE0) {
        if (!s[0] || !s[1]) { *ps = (const char *)s; return 0xFFFD; }
        cp = (cp & 15) << 12 | (s[0] & 63) << 6 | (s[1] & 63); s += 2;
    } else if (cp >= 0xC0) {
        if (!s[0]) { *ps = (const char *)s; return 0xFFFD; }
        cp = (cp & 31) << 6 | (s[0] & 63); s += 1;
    }
    *ps = (const char *)s; return cp;
}

static int text_w(const VovFont *f, const char *s, int track)
{
    int w = 0;
    while (*s) { const VovGlyph *g = glyph(f, next_cp(&s)); if (g) w += g->adv + track; }
    return w > 0 ? w - track : 0;
}

static int text_w_scaled(const VovFont *f, const char *s, int track, int scale)
{
    return text_w(f, s, track) * scale;
}

static int text_scaled(Canvas *c, const VovFont *f, int x, int y, const char *s,
                       int fg, int bg, int track, int max_x, int scale)
{
    int base = 16 + pair(c, fg, bg) * 16;
    while (*s) {
        const VovGlyph *g = glyph(f, next_cp(&s));
        if (!g) continue;
        int adv = g->adv * scale;
        if (max_x && x + adv > max_x) break;
        const uint8_t *bits = f->bits + g->off;
        for (int j = 0; j < g->h * scale; ++j) {
            int py = y + g->y * scale + j;
            if (py < 0 || py >= (int)c->h) continue;
            for (int i = 0; i < g->w * scale; ++i) {
                int px = x + g->x * scale + i;
                if (px < 0 || px >= (int)c->w) continue;
                unsigned coverage = bits[(j / scale) * g->w + (i / scale)] >> 4;
                if (coverage) c->pix[(size_t)py * c->w + px] = (uint8_t)(base + coverage);
            }
        }
        x += (g->adv + track) * scale;
    }
    return x;
}

// Draws text with its baseline at y; bg is the colour under the text (for antialiasing). Returns the end x.
static int text(Canvas *c, const VovFont *f, int x, int y, const char *s, int fg, int bg, int track, int max_x)
{
    int base = 16 + pair(c, fg, bg) * 16;
    while (*s) {
        const VovGlyph *g = glyph(f, next_cp(&s));
        if (!g) continue;
        if (max_x && x + g->adv > max_x) break;
        const uint8_t *b = f->bits + g->off;
        for (int j = 0; j < g->h; j++) {
            int py = y + g->y + j; if (py < 0 || py >= (int)c->h) continue;
            for (int i = 0; i < g->w; i++) {
                int px = x + g->x + i; if (px < 0 || px >= (int)c->w) continue;
                unsigned v = b[j * g->w + i] >> 4;
                if (v) c->pix[(size_t)py * c->w + px] = (uint8_t)(base + v);
            }
        }
        x += g->adv + track;
    }
    return x;
}

static void fmt_x10(char *o, unsigned v, int frac)   // "60" or "24.1"
{
    char t[12]; int n = 0; unsigned w = v / 10;
    do { t[n++] = (char)('0' + w % 10); w /= 10; } while (w && n < 10);
    while (n) *o++ = t[--n];
    if (frac) { *o++ = '.'; *o++ = (char)('0' + v % 10); }
    *o = 0;
}

static uint32_t hash(const void *p, size_t n)
{
    const uint8_t *b = (const uint8_t *)p; uint32_t h = 2166136261u;
    while (n--) { h ^= *b++; h *= 16777619u; }
    return h ? h : 1;
}

static const uint8_t *g_last;
void vov_init(uint8_t *mem)
{
    g_mem = mem; g_buf_sz = VOV_BUF_SZ; g_nbuf = VOV_NBUF; g_max_h = VOV_MAX_H; g_cur = 0; g_tick = 0; g_last = 0;
    for (unsigned i = 0; i < VOV_NBUF; i++) { g_hash[i] = 0; g_used[i] = 0; }
}
void vov_init_size(uint8_t *mem, size_t size)
{
    if (size >= VOV_MEM_SZ) { vov_init(mem); return; }
    vov_init(mem);
    if (size >= 2u * VOV_BUF_SZ) { g_nbuf = (unsigned)(size / VOV_BUF_SZ); return; }   // fewer full buffers (less margin against a deep queue)
    g_nbuf = 1; g_buf_sz = size;
    size_t h = (size - VOV_PAL_SZ) / VOV_W;
    g_max_h = (unsigned)(h > VOV_MAX_H ? VOV_MAX_H : h) & ~15u;
}
const uint8_t *vov_pal_ptr(void) { return g_last; }
const uint8_t *vov_pix_ptr(void) { return g_last ? g_last + VOV_PAL_SZ : 0; }

static int pick(uint32_t h)  // returns buffer to use; draws needed when its hash is 0 (a recycled, least recently used buffer)
{
    if (g_nbuf <= 1) { if (g_hash[g_cur] == h) return g_cur; g_hash[g_cur] = 0; return g_cur; }
    g_tick++;
    for (unsigned i = 0; i < g_nbuf; i++) if (g_hash[i] == h) { g_used[i] = g_tick; g_cur = (int)i; return g_cur; }
    unsigned v = 0;
    for (unsigned i = 1; i < g_nbuf; i++) if (g_used[i] < g_used[v]) v = i;
    g_cur = (int)v; g_hash[v] = 0; g_used[v] = g_tick; return g_cur;
}

// Small pixel mark from the launcher (top right of the header).
static void mark(Canvas *c, int x, int y, int s)
{
    rect(c, x, y, s, s, C_RED); rect(c, x + s, y, s, s, C_INK); rect(c, x + 3 * s, y, s, s, C_RED);
    rect(c, x + s, y + s, s, s, C_INK); rect(c, x + 2 * s, y + s, s, s, C_RED); rect(c, x + 3 * s, y + s, s, s, C_RED);
}

static void upper(char *d, const char *s, size_t cap)
{
    size_t i = 0;
    while (*s && i + 1 < cap) {
        unsigned char ch = (unsigned char)*s++;
        if (ch >= 0x80) continue;                    // drop non-ASCII (trademark signs, accents)
        d[i++] = (char)(ch >= 'a' && ch <= 'z' ? ch - 32 : ch);
    }
    d[i] = 0;
}

// Drops words from the end until s is w wide, and what then stands there alone ("-", ":").
static void fit_words(char *s, int w)
{
    size_t n = slen(s);
    while (n && text_w(&vov_mono20, s, 1) > w) {
        size_t k = n;
        while (k && s[k - 1] != ' ') k--;
        if (!k) k = n;   // one long word: a letter less
        s[--k] = 0;
        while (k && (s[k - 1] == ' ' || s[k - 1] == '-' || s[k - 1] == ':' || s[k - 1] == ',')) s[--k] = 0;
        n = k;
    }
}

// Left edge of a row's value (pill, squares or right-aligned text), as drawn by vov_menu.
static int row_value_x(const VovRow *r, int W, int PAD, int scale)
{
    if (r->kind == VOV_TOGGLE)
        return W - PAD - (text_w_scaled(&vov_mono20, r->on ? "ON" : "OFF", 1, scale) + 28 * scale);
    if (r->kind == VOV_SEGMENTS) return W - PAD - (6 * 16 * scale + 5 * 4 * scale);
    char v[28]; upper(v, r->value, sizeof(v));
    return W - PAD - text_w_scaled(&vov_mono20, v, 1, scale);
}

static void fit_words_scaled(char *s, int width, int scale)
{
    size_t n = slen(s);
    while (n && text_w_scaled(&vov_mono20, s, 1, scale) > width) {
        size_t k = n;
        while (k && s[k - 1] != ' ') k--;
        if (!k) k = n;
        s[--k] = 0;
        while (k && (s[k - 1] == ' ' || s[k - 1] == '-' ||
                     s[k - 1] == ':' || s[k - 1] == ',')) s[--k] = 0;
        n = k;
    }
}

int vov_menu(const VovMenu *m, const uint8_t **pal, const uint8_t **pix,
             unsigned *w, unsigned *h)
{
    if (!g_mem) return 0;
    const int W = (int)VOV_W;
    const int scale = m->full_screen ? 2 : 1;
    const int PAD = 24 * scale;
    const int HEAD = m->full_screen ? 340 : (m->status[0] || m->nrows ? 168 : 152);
    const int FOOT = m->full_screen ? 160 : (m->note[0] ? 84 : 56);
    int total = m->nrows > 16 ? 16 : m->nrows;
    int nrows = total, ROW = 58 * scale;

    if (m->full_screen && nrows) {
        int fill_row = ((int)g_max_h - HEAD - FOOT) / nrows;
        if (fill_row > ROW) ROW = fill_row;
        if (ROW > 180) ROW = 180;
        if (ROW < 32 * scale) {
            ROW = 32 * scale;
            nrows = ((int)g_max_h - HEAD - FOOT) / ROW;
        }
    } else if (nrows && HEAD + nrows * ROW + FOOT > (int)g_max_h) {
        int min_row = nrows > 11 ? 32 : 40;
        ROW = ((int)g_max_h - HEAD - FOOT) / nrows;
        if (ROW < min_row) {
            ROW = min_row;
            nrows = ((int)g_max_h - HEAD - FOOT) / ROW;
        }
    }

    int first = 0;
    if (total > nrows && nrows > 0) {
        first = m->sel - nrows / 2;
        if (first < 0) first = 0;
        if (first > total - nrows) first = total - nrows;
    }

    unsigned content_h = (unsigned)(HEAD + nrows * ROW + FOOT);
    unsigned H = m->full_screen ? g_max_h : ((content_h + 15u) & ~15u);
    if (H > g_max_h) H = g_max_h;
    int yoff = m->full_screen ? ((int)H - (int)content_h) / 2 : 0;

    static VovMenu key;
    key = *m;
    key.out_fps_x10 = (m->out_fps_x10 + 5) / 10 * 10;
    key.game_fps_x10 = (m->game_fps_x10 + 5) / 10 * 10;
    uint32_t hs = hash(&key, sizeof(key)) ^ 0x4D454E55u;
    int buf = pick(hs);
    Canvas c; c.w = W; c.h = H;

    if (!g_hash[buf]) {
        canvas_begin(&c, buf, (unsigned)W, H);
        int bottom = yoff + (int)content_h;
        if (m->full_screen) rect(&c, 0, 0, W, (int)H, C_INK);
        rect(&c, 0, yoff, W, HEAD, C_YELLOW);

        char line[64], t[44];
        upper(t, m->title[0] ? m->title : "THE HUNTER", sizeof(t));
        const int room = W - 2 * PAD - 70 * scale;
        fit_words_scaled(t, room, scale);
        text_scaled(&c, &vov_mono20, PAD, yoff + 40 * scale, t,
                    C_INK, C_YELLOW, 1, W - PAD - 70 * scale, scale);
        mark(&c, W - PAD - 56 * scale, yoff + 22 * scale, 14 * scale);

        if (m->show_fps) {
            fmt_x10(line, (m->out_fps_x10 + 5) / 10 * 10, 0);
            int x = text(&c, &vov_big84, PAD - 4, yoff + 134, line,
                         C_INK, C_YELLOW, -2, 0);
            char from[24] = "FROM ";
            fmt_x10(from + 5, (m->game_fps_x10 + 5) / 10 * 10, 0);
            if (key.out_fps_x10 != key.game_fps_x10)
                text(&c, &vov_mono20, x + 12, yoff + 130, from,
                     C_INK, C_YELLOW, 1, 0);
        } else {
            upper(t, m->section[0] ? m->section : "MENU", sizeof(t));
            text_scaled(&c, &vov_text25, PAD - 8, yoff + 258, t,
                        C_INK, C_YELLOW, 0, W - PAD, scale);
        }

        if (m->status[0]) {
            upper(t, m->status, sizeof(t));
            text_scaled(&c, &vov_mono20, PAD, yoff + 310, t,
                        C_INK, C_YELLOW, 0, W - PAD, scale);
        }

        for (int i = 0; i < nrows; i++) {
            int ri = first + i;
            const VovRow *r = &m->rows[ri];
            int y = yoff + HEAD + i * ROW;
            int sel = ri == m->sel, bg = sel ? C_SEL : C_CREAM;
            rect(&c, 0, y, W, ROW, bg);
            if (sel) rect(&c, 0, y, 12 * scale, ROW, C_INK);
            int ty = y + ROW / 2 + 9 * scale;
            int bx = text_scaled(&c, &vov_text25, PAD, ty,
                                 sel ? "> " : "", C_INK, bg, 0, 0, scale);
            int lmax = W / 2 + 40 * scale;

            if (r->tag > VOV_TAG_NONE && r->tag <= VOV_TAG_LIMITED) {
                static const char *const words[5] = { "", "ACTIVE", "READY", "INERT", "LIMITED" };
                static const int cols[5] = { C_INK, C_BLUE, C_INK, C_RED, C_RED };
                const char *word = words[r->tag];
                int tx = row_value_x(r, W, PAD, scale) - 12 * scale -
                         text_w_scaled(&vov_mono20, word, 1, scale);
                text_scaled(&c, &vov_mono20, tx, ty - scale, word,
                            cols[r->tag], bg, 1, 0, scale);
                lmax = tx - 8 * scale;
            }

            text_scaled(&c, &vov_text25, bx, ty, r->label,
                        C_INK, bg, 0, lmax, scale);

            if (r->kind == VOV_TOGGLE) {
                const char *value = r->on ? "ON" : "OFF";
                int tw = text_w_scaled(&vov_mono20, value, 1, scale);
                int pw = tw + 28 * scale, ph = 30 * scale;
                int px = W - PAD - pw, py = y + (ROW - ph) / 2;
                rect(&c, px, py, pw, ph, r->on ? C_RED : C_GREY);
                round_corners(&c, px, py, pw, ph, 15 * scale);
                for (int j = py; j < py + ph; j++)
                    for (int k = px; k < px + pw; k++)
                        if (c.pix[(size_t)j * c.w + k] == C_NONE)
                            c.pix[(size_t)j * c.w + k] = (uint8_t)bg;
                text_scaled(&c, &vov_mono20, px + 14 * scale,
                            py + 22 * scale, value,
                            r->on ? C_INK : C_CREAM,
                            r->on ? C_RED : C_GREY, 1, 0, scale);
            } else if (r->kind == VOV_SEGMENTS) {
                int n = (r->pct * 6 + 50) / 100;
                int side = 16 * scale, gap = 4 * scale;
                int x0 = W - PAD - (6 * side + 5 * gap);
                for (int k = 0; k < 6; k++) {
                    int sx = x0 + k * (side + gap);
                    int sy = y + (ROW - side) / 2;
                    if (k < n) rect(&c, sx, sy, side, side, C_BLUE);
                    else frame(&c, sx, sy, side, side, 2 * scale, C_INK);
                }
            } else {
                char value[28]; upper(value, r->value, sizeof(value));
                int tw = text_w_scaled(&vov_mono20, value, 1, scale);
                text_scaled(&c, &vov_mono20, W - PAD - tw, ty - scale,
                            value, C_INK, bg, 1, 0, scale);
            }

            if (i + 1 < nrows && !sel && (ri + 1) != m->sel)
                rect(&c, PAD, y + ROW - 2 * scale,
                     W - 2 * PAD, 2 * scale, C_INK);
        }

        int fy = yoff + HEAD + nrows * ROW;
        rect(&c, 0, fy, W, (int)H - fy, C_INK);
        text_scaled(&c, &vov_mono20, PAD, fy + 35 * scale,
                    m->hints, C_CREAM, C_INK, 1, W - PAD, scale);
        if (m->note[0]) {
            upper(t, m->note, sizeof(t));
            text_scaled(&c, &vov_mono20, PAD, fy + 67 * scale,
                        t, C_YELLOW, C_INK, 0, W - PAD, scale);
        }
        if ((int)H > bottom) rect(&c, 0, bottom, W, (int)H - bottom, C_INK);
        if (!m->full_screen) round_corners(&c, 0, 0, W, (int)H, 12);
        vov_commit(&c, buf);
        g_hash[buf] = hs;
    }

    uint8_t *base = g_mem + (size_t)buf * g_buf_sz;
    g_last = base;
    *pal = base;
    *pix = base + VOV_PAL_SZ;
    *w = (unsigned)W;
    *h = H;
    return 1;
}

int vov_counter(const VovCounter *k, const uint8_t **pal, const uint8_t **pix, unsigned *w, unsigned *h)
{
    if (!g_mem) return 0;
    char num[12], raw_ms[16], ms[48];
    fmt_x10(num, (k->out_fps_x10 + 5) / 10 * 10, 0);
    fmt_x10(raw_ms, k->frame_ms_x10, 1);
    size_t rn = slen(raw_ms); raw_ms[rn] = ' '; raw_ms[rn + 1] = 'M'; raw_ms[rn + 2] = 'S'; raw_ms[rn + 3] = 0;
    if (k->detailed && k->badge[0]) {
        upper(ms, k->badge, 24);
        size_t bn = slen(ms);
        const char *sep = " · ";
        while (*sep && bn + 1 < sizeof(ms)) ms[bn++] = *sep++;
        for (size_t i = 0; raw_ms[i] && bn + 1 < sizeof(ms); i++) ms[bn++] = raw_ms[i];
        ms[bn] = 0;
    } else {
        size_t i = 0;
        for (; raw_ms[i] && i + 1 < sizeof(ms); i++) ms[i] = raw_ms[i];
        ms[i] = 0;
    }
    size_t n = slen(ms);
    int nw = text_w(&vov_big40, num, -1) + 32, mw = k->detailed ? text_w(&vov_mono20, ms, 1) + 36 : 0;
    unsigned W = ((unsigned)(nw + mw) + 15u) & ~15u, H = 64;
    if (W > VOV_W) W = VOV_W;
    VovCounter key = *k; key.out_fps_x10 = (k->out_fps_x10 + 5) / 10 * 10;
    uint32_t hs = hash(&key, sizeof(key)) ^ hash(ms, n) ^ 0x434E5452u;
    int buf = pick(hs);
    if (!g_hash[buf]) {
        Canvas c; canvas_begin(&c, buf, W, H);
        int split = (int)W > nw ? (int)W - nw : 0;
        if (!mw) rect(&c, 0, 0, split, (int)H, C_NONE);
        if (mw) { rect(&c, 0, 0, split, (int)H, C_INK); text(&c, &vov_mono20, 18, 40, ms, C_YELLOW, C_INK, 1, split - 8); }
        rect(&c, split, 0, nw, (int)H, C_YELLOW);
        text(&c, &vov_big40, split + 16, 47, num, C_INK, C_YELLOW, -1, 0);
        round_corners(&c, 0, 0, (int)W, (int)H, 10);
        vov_commit(&c, buf);
        g_hash[buf] = hs;
    }
    uint8_t *base = g_mem + (size_t)buf * g_buf_sz;
    g_last = base; *pal = base; *pix = base + VOV_PAL_SZ; *w = W; *h = H;
    return 1;
}

