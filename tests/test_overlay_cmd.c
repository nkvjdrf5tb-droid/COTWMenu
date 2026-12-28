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
    uint32_t dcb[32];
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
    target.regs[4] = (10u << 2) | (1u << 31);
    target.regs[5] = 8u;

    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, &marker, dcb, &size) == 1);
    assert(size == 32u * sizeof(uint32_t));
    assert(table[8] == (uint32_t)(target.base_address >> 8));
    assert(table[9] == (((uint32_t)(target.base_address >> 40) & 0xFFu) |
                        (10u << 20)));
    assert(table[10] == (2047u | (1087u << 14)));
    assert(((table[11] >> 20) & 0x1Fu) == 8u);
    assert(table[12] == (2047u << 13));
    assert(table[14] == (1u << 24));
    assert(table[128] == (uint32_t)(uintptr_t)palette);
    assert(table[130] == VOV_PAL_SZ);
    assert(table[134] == VOV_PIX_SZ);
    assert(table[139] == ((VOV_W / 16u) | ((VOV_MAX_H / 16u) << 8) |
                          (224u << 16) | (2u << 24)));
    assert(dcb[0] == 0xC0027602u);
    assert(dcb[1] == 0x240u);
    assert(dcb[4] == 0xC0027602u);
    assert(dcb[5] == 0x20Cu);
    assert(dcb[8] == 0xC0027602u);
    assert(dcb[9] == 0x212u);
    assert(dcb[12] == 0xC0031502u);
    assert(dcb[13] == (VOV_W + 7u) / 8u);
    assert(dcb[14] == (VOV_MAX_H + 7u) / 8u);
    assert(dcb[26] == 0xC0044700u);
    assert(dcb[27] == 0x528u);
    assert(dcb[28] == (uint32_t)(uintptr_t)&marker);

    target.slot = 1;
    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, &marker, dcb, &size) == 0);
    target.slot = 0;
    target.regs[4] = (7u << 2);
    assert(cotw_overlay_build_dcb(&target, palette, pixels, table,
                                  shader, &marker, dcb, &size) == 0);
    free(pixels);
    return 0;
}
