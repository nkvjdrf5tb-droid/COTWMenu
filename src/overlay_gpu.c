#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <Common.h>

#include "menu_view.h"
#include "osd8_shader.h"
#include "overlay_gpu.h"
#include "pad_worker.h"

#define OVL_ALLOC_BYTES 0x410000u
#define OVL_BITMAP_BYTES 0x400000u
#define OVL_TABLE_OFFSET 0x400000u
#define OVL_SHADER_OFFSET 0x401000u
#define OVL_DCB_OFFSET 0x402000u
#define OVL_ALPHA 224u
#define OVL_TILE_MODE_MAX 31u
#define OVL_SUPPORTED_FORMAT_8888 10u
#define OVL_SUPPORTED_FORMAT_1010102 9u

#define PKT3(op, nbody, st) \
    (0xC0000000u | (((uint32_t)(nbody) - 1u) << 16) | \
     ((uint32_t)(op) << 8) | ((uint32_t)(st) << 1))

static uint8_t *g_overlay_memory;
static long g_overlay_physical;
static int g_overlay_ready;

static void make_texture_descriptor(uint32_t *t, const cotw_pm4_target *target)
{
    uint32_t format = (target->regs[4] >> 2) & 0x1Fu;
    uint32_t tile = target->regs[5] & 0x1Fu;
    uint32_t neo = (target->regs[4] >> 31) & 1u;
    uint64_t address = target->base_address;

    t[0] = (uint32_t)(address >> 8);
    t[1] = (uint32_t)((address >> 40) & 0xFFu) | (format << 20);
    t[2] = (target->width - 1u) | ((target->height - 1u) << 14);
    t[3] = 4u | (5u << 3) | (6u << 6) | (7u << 9) |
           (tile << 20) | (9u << 28);
    t[4] = (target->width - 1u) << 13;
    t[5] = 0;
    t[6] = neo ? (1u << 24) : 0u;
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

static int valid_target(const cotw_pm4_target *target)
{
    uint32_t format;
    if (!target || !target->base_address || target->slot != 0 ||
        target->width < VOV_W || target->height < VOV_MAX_H ||
        target->width > 16384u || target->height > 16384u)
        return 0;
    format = (target->regs[4] >> 2) & 0x1Fu;
    if (format != OVL_SUPPORTED_FORMAT_8888 &&
        format != OVL_SUPPORTED_FORMAT_1010102)
        return 0;
    return (target->regs[5] & 0x1Fu) <= OVL_TILE_MODE_MAX;
}

int cotw_overlay_build_dcb(const cotw_pm4_target *target,
                           const uint8_t *palette, const uint8_t *pixels,
                           uint32_t *table, const uint32_t *shader,
                           uint32_t *dcb, uint32_t *out_size)
{
    uint64_t table_address, shader_address;
    uint32_t *p;
    if (!valid_target(target) || !palette || !pixels || !table ||
        !shader || !dcb || !out_size)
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
    table[138] = 0; /* full-screen origin */
    table[139] = (VOV_W / 16u) | ((VOV_MAX_H / 16u) << 8) |
                 (OVL_ALPHA << 16) | (2u << 24); /* write current target */

    table_address = (uint64_t)(uintptr_t)table;
    shader_address = (uint64_t)(uintptr_t)shader;
    p = dcb;

    *p++ = PKT3(0x76, 3, 1);
    *p++ = 0x240;
    *p++ = (uint32_t)table_address;
    *p++ = (uint32_t)(table_address >> 32);

    *p++ = PKT3(0x76, 3, 1);
    *p++ = 0x20C;
    *p++ = (uint32_t)(shader_address >> 8);
    *p++ = (uint32_t)(shader_address >> 40);

    *p++ = PKT3(0x76, 3, 1);
    *p++ = 0x212;
    *p++ = OSD8_RSRC1;
    *p++ = OSD8_RSRC2;

    *p++ = PKT3(0x15, 4, 1);
    *p++ = (VOV_W + 7u) / 8u;
    *p++ = (VOV_MAX_H + 7u) / 8u;
    *p++ = 1;
    *p++ = 1;

    *p++ = PKT3(0x46, 1, 0);
    *p++ = 0x407;

    *p++ = PKT3(0x58, 6, 0);
    *p++ = 0x80400000u;
    *p++ = 1;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0x0Au;

    *out_size = (uint32_t)((uintptr_t)p - (uintptr_t)dcb);
    return 1;
}

int cotw_overlay_gpu_init(void)
{
    int32_t rc;
    void *mapped = 0;
    if (g_overlay_ready) return 0;

    rc = sceKernelAllocateDirectMemory(0,
        (long)sceKernelGetDirectMemorySize(), OVL_ALLOC_BYTES,
        0x10000, 3, &g_overlay_physical);
    if (rc != 0) return rc;

    rc = sceKernelMapDirectMemory(&mapped, OVL_ALLOC_BYTES, 0x33, 0,
                                  g_overlay_physical, 0x10000);
    if (rc != 0 || !mapped) {
        (void)sceKernelReleaseDirectMemory(g_overlay_physical, OVL_ALLOC_BYTES);
        g_overlay_physical = 0;
        return rc ? rc : -1;
    }

    g_overlay_memory = (uint8_t *)mapped;
    memset(g_overlay_memory, 0, OVL_ALLOC_BYTES);
    memcpy(g_overlay_memory + OVL_SHADER_OFFSET, osd8_code,
           sizeof(osd8_code));
    vov_init_size(g_overlay_memory, OVL_BITMAP_BYTES);
    __asm__ volatile("sfence" ::: "memory");
    g_overlay_ready = 1;
    return 0;
}

int cotw_overlay_gpu_prepare(const cotw_pm4_target *target,
                             void **out_dcb, uint32_t *out_size)
{
    cotw_menu_state state;
    VovMenu view;
    const uint8_t *palette = 0, *pixels = 0;
    unsigned width = 0, height = 0;
    uint8_t *table, *shader, *dcb;
    uint32_t size = 0;

    if (!g_overlay_ready || !out_dcb || !out_size ||
        !valid_target(target))
        return 0;
    if (cotw_pad_worker_snapshot(&state) != 0 ||
        !cotw_menu_build_view(&state, &view))
        return 0;
    if (!vov_menu(&view, &palette, &pixels, &width, &height) ||
        width != VOV_W || height != VOV_MAX_H)
        return 0;

    table = (uint8_t *)g_overlay_memory + OVL_TABLE_OFFSET;
    shader = (uint8_t *)g_overlay_memory + OVL_SHADER_OFFSET;
    dcb = (uint8_t *)g_overlay_memory + OVL_DCB_OFFSET;

    if (!cotw_overlay_build_dcb(target, palette, pixels,
                                (uint32_t *)table, (const uint32_t *)shader,
                                (uint32_t *)dcb, &size))
        return 0;

    __asm__ volatile("sfence" ::: "memory");
    *out_dcb = dcb;
    *out_size = size;
    return 1;
}

void cotw_overlay_gpu_shutdown(void)
{
    if (!g_overlay_ready) return;
    (void)sceKernelMunmap(g_overlay_memory, OVL_ALLOC_BYTES);
    (void)sceKernelReleaseDirectMemory(g_overlay_physical, OVL_ALLOC_BYTES);
    g_overlay_memory = 0;
    g_overlay_physical = 0;
    g_overlay_ready = 0;
}
