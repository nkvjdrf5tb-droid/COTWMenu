#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "overlay_cmd.h"
#include "osd8_shader.h"
#include "vov.h"

int main(void)
{
    cotw_pm4_target target;
    uint8_t palette[VOV_PAL_SZ];
    uint8_t *pixels = (uint8_t *)malloc(VOV_PIX_SZ);
    uint32_t table[0x230 / 4];
    uint32_t shader[OSD8_NWORDS];
    uint32_t dcb[128];
    uint32_t size = 0;
    volatile uint64_t marker = 0;

    memset(&target, 0, sizeof(target));
    memset(palette, 0, sizeof(palette));
    memset(shader, 0, sizeof(shader));
    assert(pixels != 0);
    memset(table, 0xA5, sizeof(table));
    memset(dcb, 0, sizeof(dcb));
    target.base_address = 0x0000123456789A00ull;
    target.width = 2048;
    target.height = 1088;
    target.slot = 0;
    target.regs[4] = (10u << 2);
    target.regs[5] = 8u;

    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, dcb, &size) == 1);
    assert(size == 63u * sizeof(uint32_t));
    assert(cotw_overlay_append_completion_marker(
        dcb, &size, sizeof(dcb), &marker) == 1);
    assert(size == 69u * sizeof(uint32_t));
    assert(table[8] == (uint32_t)(target.base_address >> 8));
    assert(table[9] == (((uint32_t)(target.base_address >> 40) & 0xFFu) |
                        (10u << 20)));
    assert(table[10] == (2047u | (1087u << 14)));
    assert(((table[11] >> 20) & 0x1Fu) == 8u);
    assert(table[12] == (2047u << 13));
    assert(table[14] == 0u);
    assert(table[138] == (64u | (8u << 16)));
    assert(table[128] == (uint32_t)(uintptr_t)palette);
    assert(table[130] == VOV_PAL_SZ);
    assert(table[134] == VOV_PIX_SZ);
    assert(table[139] == ((VOV_W / 16u) | ((VOV_MAX_H / 16u) << 8) |
                          (224u << 16) | (2u << 24)));

    assert(dcb[0] == 0xC0004600u);
    assert(dcb[2] == 0xC0004600u);
    assert(dcb[4] == 0xC0055800u);
    assert(dcb[25] == 0xC0037602u);
    assert(dcb[26] == 0x207u);
    assert(dcb[27] == 64u && dcb[28] == 1u && dcb[29] == 1u);
    assert(dcb[30] == 0xC0027602u);
    assert(dcb[31] == 0x240u);
    assert(dcb[34] == 0xC0027602u);
    assert(dcb[35] == 0x20Cu);
    assert(dcb[38] == 0xC0027602u);
    assert(dcb[39] == 0x212u);
    assert(dcb[42] == 0xC0031502u);
    assert(dcb[43] == (VOV_W + 7u) / 8u);
    assert(dcb[44] == (VOV_MAX_H + 7u) / 8u);
    assert(dcb[63] == 0xC0044700u);
    assert(dcb[64] == 0x528u);
    assert(dcb[65] == (uint32_t)(uintptr_t)&marker);
    assert(dcb[67] == 1u && dcb[68] == 0u);

    /* The GNM driver requires PrepareFlip to occupy the final 64 dwords.
     * The completion EOP must precede that packet, never follow it. */
    {
        uint32_t ordered_dcb[160] = {0};
        uint32_t flip_tail[64] = {0};
        uint32_t ordered_size = 63u * sizeof(uint32_t);
        volatile uint64_t ordered_marker = 0;
        memcpy(ordered_dcb, dcb, ordered_size);
        flip_tail[0] = 0xC03E1000u;
        flip_tail[1] = 0x68750777u;
        flip_tail[63] = 0xA5A5A5A5u;
        assert(cotw_overlay_append_completion_before_tail(
            ordered_dcb, &ordered_size, sizeof(ordered_dcb),
            &ordered_marker, flip_tail, sizeof(flip_tail)) == 1);
        assert(ordered_size == (63u + 3u + 6u + 64u) * sizeof(uint32_t));
        assert((ordered_size & 31u) == 0u);
        assert(ordered_dcb[63] == 0x80000000u); /* alignment NOPs */
        assert(ordered_dcb[65] == 0x80000000u);
        assert(ordered_dcb[66] == 0xC0044700u); /* EOP before flip */
        assert(ordered_dcb[72] == 0xC03E1000u); /* PrepareFlip begins */
        assert(ordered_dcb[73] == 0x68750777u);
        assert(ordered_dcb[ordered_size / 4u - 1u] == 0xA5A5A5A5u);
        assert(ordered_dcb[ordered_size / 4u - 64u] == 0xC03E1000u);
    }

    /* 720p selects a 1.75x source step and centers the 1072px source panel. */
    target.width = 1280u;
    target.height = 720u;
    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, dcb, &size) == 1);
    assert(table[138] == ((2u << 12) | (2u << 16)));
    assert(dcb[43] == 160u && dcb[44] == 90u);

    /* 900p chooses the 1.25x step; 4K keeps the native panel centered. */
    target.width = 1600u;
    target.height = 900u;
    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, dcb, &size) == 1);
    assert(table[138] == (32u | (1u << 12) | (21u << 16)));
    assert(dcb[43] == 192u && dcb[44] == 108u);

    target.width = 3840u;
    target.height = 2160u;
    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, dcb, &size) == 1);
    assert(table[138] == (960u | (544u << 16)));
    assert(dcb[43] == 240u && dcb[44] == 134u);

    target.width = 2048u;
    target.height = 1088u;
    target.slot = 1;
    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, dcb, &size) == 0);
    target.slot = 0;
    target.regs[4] = (7u << 2);
    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, dcb, &size) == 0);
    target.regs[4] = (10u << 2) | (1u << 14);
    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, dcb, &size) == 0);
    free(pixels);
    return 0;
}
