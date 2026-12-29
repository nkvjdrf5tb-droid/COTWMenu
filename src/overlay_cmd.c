#include <stdint.h>
#include <string.h>
#include "overlay_cmd.h"
#include "osd8_shader.h"
#include "vov.h"

#define OVL_ALPHA 224u
#define OVL_SUPPORTED_FORMAT_8888 10u
#define OVL_SUPPORTED_FORMAT_1010102 9u
#define PKT3(op, nbody, st) \
    (0xC0000000u | (((uint32_t)(nbody) - 1u) << 16) | \
     ((uint32_t)(op) << 8) | ((uint32_t)(st) << 1))

static void make_texture_descriptor(uint32_t *t,
                                    const cotw_pm4_target *target)
{
    uint32_t format = (target->regs[4] >> 2) & 0x1Fu;
    uint32_t tile = target->regs[5] & 0x1Fu;
    uint64_t address = target->base_address;

    t[0] = (uint32_t)(address >> 8);
    t[1] = (uint32_t)((address >> 40) & 0xFFu) | (format << 20);
    t[2] = (target->width - 1u) | ((target->height - 1u) << 14);
    t[3] = 4u | (5u << 3) | (6u << 6) | (7u << 9) |
           (tile << 20) | (9u << 28);
    t[4] = (target->width - 1u) << 13;
    t[5] = 0;
    t[6] = 0;
    t[7] = 0;
}

static void make_buffer_descriptor(uint32_t *v, uint64_t address,
                                   uint32_t bytes)
{
    v[0] = (uint32_t)address;
    v[1] = (uint32_t)(address >> 32) & 0xFFFFu;
    v[2] = bytes;
    v[3] = 0x00027FACu;
}

static int overlay_viewport(const cotw_pm4_target *target,
                            uint32_t *x, uint32_t *y, uint32_t *scale,
                            uint32_t *dispatch_x, uint32_t *dispatch_y)
{
    if (!target || !x || !y || !scale || !dispatch_x || !dispatch_y ||
        target->width < 1280u || target->height < 720u)
        return 0;

    for (uint32_t s = 0; s <= 15u; ++s) {
        uint32_t step = 256u + 64u * s;
        uint32_t w = (VOV_W * 256u + step - 1u) / step;
        uint32_t h = (VOV_MAX_H * 256u + step - 1u) / step;
        if (w <= target->width && h <= target->height) {
            *x = (target->width - w) / 2u;
            *y = (target->height - h) / 2u;
            *scale = s;
            *dispatch_x = (w + 7u) / 8u;
            *dispatch_y = (h + 7u) / 8u;
            return *x <= 4095u && *y <= 4095u;
        }
    }
    return 0;
}

static int valid_target(const cotw_pm4_target *target)
{
    uint32_t format;
    if (!target || !target->base_address || target->slot != 0 ||
        target->width < 1280u || target->height < 720u ||
        target->width > 16384u || target->height > 16384u)
        return 0;
    format = (target->regs[4] >> 2) & 0x1Fu;
    if (target->regs[4] & (1u << 31)) return 0;
    if (target->regs[4] & ((1u << 13) | (1u << 14) |
                           (3u << 26) | (1u << 28)))
        return 0;
    return format == OVL_SUPPORTED_FORMAT_8888 ||
           format == OVL_SUPPORTED_FORMAT_1010102;
}

int cotw_overlay_build_dcb(const cotw_pm4_target *target,
                           const uint8_t *palette, const uint8_t *pixels,
                           uint32_t *table, const uint32_t *shader,
                           uint32_t *dcb, uint32_t *out_size)
{
    uint64_t table_address, shader_address, target_bytes;
    uint32_t *p, x0, y0, scale, dispatch_x, dispatch_y;
    if (!valid_target(target) || !palette || !pixels || !table ||
        !shader || !dcb || !out_size ||
        !overlay_viewport(target, &x0, &y0, &scale,
                          &dispatch_x, &dispatch_y))
        return 0;

    memset(table, 0, 0x230u);
    make_texture_descriptor(table + 8, target);
    make_texture_descriptor(table + 16, target);
    make_buffer_descriptor(table + 128, (uint64_t)(uintptr_t)palette,
                           VOV_PAL_SZ);
    make_buffer_descriptor(table + 132, (uint64_t)(uintptr_t)pixels,
                           VOV_PIX_SZ);
    table[136] = 0;
    table[137] = 0;
    table[138] = x0 | (scale << 12) | (y0 << 16);
    table[139] = (VOV_W / 16u) | ((VOV_MAX_H / 16u) << 8) |
                 (OVL_ALPHA << 16) | (2u << 24);

    target_bytes = (uint64_t)target->width *
                   ((target->height + 15u) & ~15u) * 4u;
    table_address = (uint64_t)(uintptr_t)table;
    shader_address = (uint64_t)(uintptr_t)shader;
    p = dcb;

    /* Match the GNM preamble used by the validated OSD8 path:
     * synchronize PFP/CB caches, establish the 64-thread compute group,
     * dispatch the palette compositor, then flush before the flip tail. */
    *p++ = PKT3(0x46, 1, 0);
    *p++ = 0x2Eu;
    *p++ = PKT3(0x46, 1, 0);
    *p++ = 0x407u;

    *p++ = PKT3(0x58, 6, 0);
    *p++ = 0x82003FC0u;
    *p++ = (uint32_t)(target_bytes >> 8);
    *p++ = 0;
    *p++ = (uint32_t)(target->base_address >> 8);
    *p++ = (uint32_t)(target->base_address >> 40);
    *p++ = 0x0Au;

    *p++ = PKT3(0x58, 6, 0);
    *p++ = 0x80C40000u;
    *p++ = 0xFFFFFFFFu;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0x0Au;

    *p++ = PKT3(0x58, 6, 0);
    *p++ = 0x88400000u;
    *p++ = 1;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0x0Au;

    *p++ = PKT3(0x76, 4, 1);
    *p++ = 0x207u;
    *p++ = 64;
    *p++ = 1;
    *p++ = 1;

    *p++ = PKT3(0x76, 3, 1);
    *p++ = 0x240u;
    *p++ = (uint32_t)table_address;
    *p++ = (uint32_t)(table_address >> 32);

    *p++ = PKT3(0x76, 3, 1);
    *p++ = 0x20Cu;
    *p++ = (uint32_t)(shader_address >> 8);
    *p++ = (uint32_t)(shader_address >> 40);

    *p++ = PKT3(0x76, 3, 1);
    *p++ = 0x212u;
    *p++ = OSD8_RSRC1;
    *p++ = OSD8_RSRC2;

    *p++ = PKT3(0x15, 4, 1);
    *p++ = dispatch_x;
    *p++ = dispatch_y;
    *p++ = 1;
    *p++ = 1;

    *p++ = PKT3(0x46, 1, 0);
    *p++ = 0x407u;

    *p++ = PKT3(0x58, 6, 0);
    *p++ = 0x80400000u;
    *p++ = 1;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0x0Au;

    *p++ = PKT3(0x58, 6, 0);
    *p++ = 0x80C40000u;
    *p++ = 0xFFFFFFFFu;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0x0Au;

    *out_size = (uint32_t)((uintptr_t)p - (uintptr_t)dcb);
    return 1;
}


int cotw_overlay_append_completion_marker(uint32_t *dcb, uint32_t *size,
                                          uint32_t capacity_bytes,
                                          volatile uint64_t *marker)
{
    uint32_t *p;
    uintptr_t address;
    const uint32_t packet_bytes = 6u * sizeof(uint32_t);

    if (!dcb || !size || !marker || (*size & 3u) ||
        *size > capacity_bytes || packet_bytes > capacity_bytes - *size)
        return 0;

    address = (uintptr_t)marker;
    p = dcb + (*size / sizeof(uint32_t));
    *p++ = PKT3(0x47, 5, 0);
    *p++ = 0x528u;
    *p++ = (uint32_t)address;
    *p++ = 0x60000000u | ((uint32_t)(address >> 32) & 0xFFFFu);
    *p++ = 1u; /* nonzero EOP completion value; zero means still in flight */
    *p++ = 0;
    *size += packet_bytes;
    return 1;
}

int cotw_overlay_append_completion_before_tail(
    uint32_t *dcb, uint32_t *size, uint32_t capacity_bytes,
    volatile uint64_t *marker, const void *tail, uint32_t tail_bytes)
{
    const uint32_t completion_bytes = 6u * sizeof(uint32_t);
    uint32_t pad_bytes;
    uint32_t *pad;
    if (!dcb || !size || !marker || !tail || !tail_bytes ||
        (tail_bytes & 3u) || (*size & 3u) ||
        *size > capacity_bytes)
        return 0;

    /* GNM command buffers are 32-byte sized. The final 64-dword PrepareFlip
     * packet is itself 32-byte aligned, so pad the compositor prefix before
     * the EOP until the complete DCB (including the tail) is 32-byte sized. */
    pad_bytes = (uint32_t)(0u - (*size + completion_bytes + tail_bytes)) & 31u;
    if (completion_bytes > capacity_bytes - *size ||
        pad_bytes > capacity_bytes - *size - completion_bytes ||
        tail_bytes > capacity_bytes - *size - completion_bytes - pad_bytes)
        return 0;

    pad = dcb + (*size / sizeof(uint32_t));
    for (uint32_t i = 0; i < pad_bytes / sizeof(uint32_t); ++i)
        pad[i] = 0x80000000u; /* Type-2 NOP */
    *size += pad_bytes;

    /* The EOP retires compositor work. PrepareFlip must remain the final
     * 64 dwords, because the GNM driver searches only at that exact location. */
    if (!cotw_overlay_append_completion_marker(
            dcb, size, capacity_bytes, marker))
        return 0;
    memcpy((uint8_t *)dcb + *size, tail, tail_bytes);
    *size += tail_bytes;
    return (*size & 31u) == 0u;
}
