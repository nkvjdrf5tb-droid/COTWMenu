#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <Common.h>

#include "menu_view.h"
#include "osd8_shader.h"
#include "overlay_cmd.h"
#include "overlay_gpu.h"
#include "pad_worker.h"

#define OVL_SLOT_COUNT 8u
#define OVL_SLOT_BYTES 0x1000u
#define OVL_ALIGN_UP(value, alignment) \
    (((value) + ((alignment) - 1u)) & ~((alignment) - 1u))
#define OVL_BITMAP_BYTES VOV_MEM_SZ
#define OVL_SHADER_OFFSET OVL_ALIGN_UP(OVL_BITMAP_BYTES, 0x10000u)
#define OVL_TABLE_OFFSET (OVL_SHADER_OFFSET + 0x1000u)
#define OVL_DCB_OFFSET (OVL_TABLE_OFFSET + OVL_SLOT_COUNT * OVL_SLOT_BYTES)
#define OVL_ALLOC_BYTES OVL_ALIGN_UP(OVL_DCB_OFFSET + \
    OVL_SLOT_COUNT * OVL_SLOT_BYTES, 0x10000u)
#define OVL_MARKER_OFFSET 0x800u

static uint8_t *g_overlay_memory;
static long g_overlay_physical;
static int g_overlay_ready;
static uint32_t g_overlay_next_slot;
static uint8_t g_overlay_slot_used[OVL_SLOT_COUNT];
static volatile uint32_t g_overlay_prepare_lock;
static volatile uint64_t g_last_present_us;

void cotw_overlay_gpu_note_presented(void)
{
    __atomic_store_n(&g_last_present_us, sceKernelGetProcessTime(), __ATOMIC_RELEASE);
}

int cotw_overlay_gpu_is_presented_recently(void)
{
    uint64_t last = __atomic_load_n(&g_last_present_us, __ATOMIC_ACQUIRE);
    uint64_t now = sceKernelGetProcessTime();
    /* Fail open: never steal gameplay controls unless a real overlay frame
     * was submitted successfully within the last quarter second. */
    return last != 0 && now >= last && (now - last) < 250000u;
}

static void cache_writeback_invalidate(const void *address, size_t bytes)
{
    uintptr_t line = (uintptr_t)address & ~(uintptr_t)63u;
    uintptr_t end = ((uintptr_t)address + bytes + 63u) & ~(uintptr_t)63u;
    for (; line < end; line += 64u)
        __asm__ volatile("clflush (%0)" : : "r"(line) : "memory");
    __asm__ volatile("mfence" : : : "memory");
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
    cache_writeback_invalidate(g_overlay_memory + OVL_SHADER_OFFSET,
                               sizeof(osd8_code));
    memset(g_overlay_slot_used, 0, sizeof(g_overlay_slot_used));
    g_overlay_next_slot = 0;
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
    volatile uint64_t *marker;
    uint32_t size = 0, slot;
    int prepared = 0;

    if (!g_overlay_ready || !out_dcb || !out_size || !target)
        return 0;
    if (__atomic_exchange_n(&g_overlay_prepare_lock, 1u, __ATOMIC_ACQUIRE))
        return 0;

    if (cotw_pad_worker_snapshot(&state) != 0 ||
        !cotw_menu_build_view(&state, &view))
        goto done;

    slot = __atomic_fetch_add(&g_overlay_next_slot, 1u, __ATOMIC_RELAXED) %
           OVL_SLOT_COUNT;
    table = g_overlay_memory + OVL_TABLE_OFFSET +
            (size_t)slot * OVL_SLOT_BYTES;
    dcb = g_overlay_memory + OVL_DCB_OFFSET +
          (size_t)slot * OVL_SLOT_BYTES;
    marker = (volatile uint64_t *)(dcb + OVL_MARKER_OFFSET);

    /* An EOP timestamp proves the previous DCB has stopped reading its table. */
    cache_writeback_invalidate((const void *)marker, sizeof(*marker));
    if (__atomic_load_n(&g_overlay_slot_used[slot], __ATOMIC_ACQUIRE) &&
        *marker == 0)
        goto done;

    if (!vov_menu(&view, &palette, &pixels, &width, &height) ||
        width != VOV_W || height != VOV_MAX_H)
        goto done;
    shader = g_overlay_memory + OVL_SHADER_OFFSET;

    if (!cotw_overlay_build_dcb(target, palette, pixels,
                                (uint32_t *)table, (const uint32_t *)shader,
                                (uint32_t *)dcb, &size))
        goto done;

    cache_writeback_invalidate(palette, VOV_PAL_SZ);
    cache_writeback_invalidate(pixels, (size_t)width * height);
    cache_writeback_invalidate(table, 0x230u);
    cache_writeback_invalidate(dcb, size);
    *marker = 0;
    cache_writeback_invalidate((const void *)marker, sizeof(*marker));
    __atomic_store_n(&g_overlay_slot_used[slot], 1, __ATOMIC_RELEASE);
    __asm__ volatile("sfence" ::: "memory");
    *out_dcb = dcb;
    *out_size = size;
    prepared = 1;

done:
    __atomic_store_n(&g_overlay_prepare_lock, 0u, __ATOMIC_RELEASE);
    return prepared;
}

void cotw_overlay_gpu_cancel(void *dcb)
{
    if (!g_overlay_memory || !dcb) return;
    for (unsigned i = 0; i < OVL_SLOT_COUNT; ++i) {
        void *slot_dcb = g_overlay_memory + OVL_DCB_OFFSET +
                         (size_t)i * OVL_SLOT_BYTES;
        if (slot_dcb == dcb) {
            volatile uint64_t *marker =
                (volatile uint64_t *)((uint8_t *)slot_dcb + OVL_MARKER_OFFSET);
            *marker = 0;
            cache_writeback_invalidate((const void *)marker, sizeof(*marker));
            __atomic_store_n(&g_overlay_slot_used[i], 0, __ATOMIC_RELEASE);
            return;
        }
    }
}

void cotw_overlay_gpu_shutdown(void)
{
    int busy = 0;
    if (!g_overlay_ready) return;

    for (unsigned waited = 0; waited < 2000; ++waited) {
        busy = 0;
        for (unsigned i = 0; i < OVL_SLOT_COUNT; ++i) {
            if (__atomic_load_n(&g_overlay_slot_used[i], __ATOMIC_ACQUIRE)) {
                volatile uint64_t *marker =
                    (volatile uint64_t *)(g_overlay_memory + OVL_DCB_OFFSET +
                    (size_t)i * OVL_SLOT_BYTES + OVL_MARKER_OFFSET);
                cache_writeback_invalidate((const void *)marker, sizeof(*marker));
                if (*marker == 0) { busy = 1; break; }
            }
        }
        if (!busy) break;
        sceKernelUsleep(1000);
    }

    g_overlay_ready = 0;
    if (busy) return; /* retain GPU-visible memory rather than free an in-flight DCB */
    (void)sceKernelMunmap(g_overlay_memory, OVL_ALLOC_BYTES);
    (void)sceKernelReleaseDirectMemory(g_overlay_physical, OVL_ALLOC_BYTES);
    g_overlay_memory = 0;
    g_overlay_physical = 0;
    memset(g_overlay_slot_used, 0, sizeof(g_overlay_slot_used));
}

int cotw_overlay_gpu_append_tail(void *dcb, uint32_t *size,
                                 const void *tail, uint32_t tail_bytes)
{
    if (!g_overlay_ready || !dcb || !size || !tail || !tail_bytes ||
        (tail_bytes & 3u))
        return 0;

    for (unsigned i = 0; i < OVL_SLOT_COUNT; ++i) {
        uint8_t *slot_dcb = g_overlay_memory + OVL_DCB_OFFSET +
                            (size_t)i * OVL_SLOT_BYTES;
        if (slot_dcb == (uint8_t *)dcb) {
            volatile uint64_t *marker =
                (volatile uint64_t *)(slot_dcb + OVL_MARKER_OFFSET);
            if (*size > OVL_MARKER_OFFSET ||
                tail_bytes > OVL_MARKER_OFFSET - *size ||
                6u * sizeof(uint32_t) >
                    OVL_MARKER_OFFSET - *size - tail_bytes)
                return 0;
            memcpy(slot_dcb + *size, tail, tail_bytes);
            *size += tail_bytes;
            if (!cotw_overlay_append_completion_marker(
                    (uint32_t *)slot_dcb, size, OVL_MARKER_OFFSET, marker))
                return 0;
            cache_writeback_invalidate(slot_dcb, *size);
            return 1;
        }
    }
    return 0;
}
