#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <orbis/libkernel.h>
#include <Common.h>
#include "elf_imports.h"
#include "gnm_hook.h"
#include "pm4_runtime.h"
#include "pm4_scan.h"
#include "overlay_gpu.h"
#include "overlay_splice.h"
#include "pad_worker.h"

#define COTW_TARGET_TITLE_ID "CUSA08661"
#define COTW_TARGET_VERSION "02.11"
#define COTW_MAIN_IMAGE_SCAN_LIMIT (256u * 1024u * 1024u)
#define COTW_MAX_GNM_IMPORTS 8u
#define COTW_MAX_VIDEO_IMPORTS 8u
#define COTW_MAX_VIDEO_BUFFERS 16u
#define COTW_KERNEL_PROT_READ 0x01
#define COTW_KERNEL_PROT_WRITE 0x02

typedef int32_t (*gnm_submit_flip_fn)(
    uint32_t, void **, uint32_t *, void **, uint32_t *,
    uint32_t, uint32_t, uint32_t, int64_t);

static uintptr_t *g_slots[COTW_MAX_GNM_IMPORTS];
static uintptr_t *g_pad_slots[COTW_MAX_GNM_IMPORTS];
static uintptr_t g_pad_originals[COTW_MAX_GNM_IMPORTS];
static size_t g_pad_slot_count;
static uintptr_t g_originals[COTW_MAX_GNM_IMPORTS];
static size_t g_slot_count;
static gnm_submit_flip_fn g_original_submit;
static int32_t g_gnm_module = -1;
typedef struct {
    uint32_t format;
    uint32_t tilingMode;
    uint32_t aspectRatio;
    uint32_t width;
    uint32_t height;
    uint32_t pitchInPixel;
    uint32_t option;
    uint32_t reserved0;
    uint64_t reserved1;
} cotw_videoout_attr;

typedef int32_t (*video_register_fn)(int32_t, int32_t, void *const *,
                                     int32_t, const cotw_videoout_attr *);

typedef int32_t (*pad_read_fn)(int32_t, OrbisPadData *);
static pad_read_fn g_original_pad_read;
static video_register_fn g_original_video_register;
static int32_t g_video_module = -1;
static uintptr_t *g_video_slots[COTW_MAX_VIDEO_IMPORTS];
static uintptr_t g_video_originals[COTW_MAX_VIDEO_IMPORTS];
static size_t g_video_slot_count;
static uintptr_t g_video_buffers[COTW_MAX_VIDEO_BUFFERS];
static uint32_t g_video_buffer_count;
static int32_t g_video_handle = -1;
static cotw_videoout_attr g_video_attr;
static OrbisPthreadMutex g_target_mutex;
static int g_target_mutex_ready;
static int g_hook_installed;
static volatile uint32_t g_active_calls;
static cotw_pm4_target g_last_target;
static int g_has_last_target;

static int mapped_readable(const void *address, size_t bytes, void *userdata)
{
    uintptr_t current = (uintptr_t)address;
    uintptr_t end;
    (void)userdata;

    if (!address || !bytes || bytes > COTW_MAIN_IMAGE_SCAN_LIMIT ||
        current > UINTPTR_MAX - bytes)
        return 0;
    end = current + bytes;

    for (unsigned i = 0; current < end && i < 64; ++i) {
        void *region_start = 0;
        void *region_end = 0;
        int32_t protection = 0;
        if (sceKernelQueryMemoryProtection((void *)current, &region_start,
                                           &region_end, &protection) != 0)
            return 0;
        if ((uintptr_t)region_start > current ||
            (uintptr_t)region_end <= current ||
            !(protection & COTW_KERNEL_PROT_READ))
            return 0;
        current = (uintptr_t)region_end;
    }
    return current >= end;
}

static int patch_pointer(uintptr_t *slot, uintptr_t replacement,
                         uintptr_t *original)
{
    void *region_start = 0;
    void *region_end = 0;
    int32_t old_protection = 0;
    int32_t writable_protection;
    long page_size = sysconf(_SC_PAGESIZE);
    uintptr_t page;

    if (!slot || !original || page_size <= 0 ||
        ((uintptr_t)slot & (sizeof(uintptr_t) - 1u)))
        return -1;
    if (sceKernelQueryMemoryProtection(slot, &region_start, &region_end,
                                       &old_protection) != 0)
        return -2;
    if ((uintptr_t)region_start > (uintptr_t)slot ||
        (uintptr_t)region_end < (uintptr_t)slot + sizeof(uintptr_t))
        return -3;

    page = (uintptr_t)slot & ~((uintptr_t)page_size - 1u);
    writable_protection = old_protection | COTW_KERNEL_PROT_WRITE;
    if (writable_protection != old_protection &&
        sceKernelMprotect((void *)page, (size_t)page_size,
                          writable_protection) != 0)
        return -4;

    *original = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    __atomic_store_n(slot, replacement, __ATOMIC_RELEASE);

    if (writable_protection != old_protection)
        (void)sceKernelMprotect((void *)page, (size_t)page_size,
                                old_protection);
    return 0;
}

static int restore_pointer(uintptr_t *slot, uintptr_t replacement)
{
    void *region_start = 0;
    void *region_end = 0;
    int32_t old_protection = 0;
    int32_t writable_protection;
    long page_size = sysconf(_SC_PAGESIZE);
    uintptr_t page;

    if (!slot || page_size <= 0 ||
        sceKernelQueryMemoryProtection(slot, &region_start, &region_end,
                                       &old_protection) != 0)
        return -1;
    if ((uintptr_t)region_start > (uintptr_t)slot ||
        (uintptr_t)region_end < (uintptr_t)slot + sizeof(uintptr_t))
        return -2;

    page = (uintptr_t)slot & ~((uintptr_t)page_size - 1u);
    writable_protection = old_protection | COTW_KERNEL_PROT_WRITE;
    if (writable_protection != old_protection &&
        sceKernelMprotect((void *)page, (size_t)page_size,
                          writable_protection) != 0)
        return -3;

    __atomic_store_n(slot, replacement, __ATOMIC_RELEASE);

    if (writable_protection != old_protection)
        (void)sceKernelMprotect((void *)page, (size_t)page_size,
                                old_protection);
    return 0;
}

static int32_t pad_read_hook(int32_t handle, OrbisPadData *data)
{
    pad_read_fn original = g_original_pad_read;
    int32_t result;
    __atomic_add_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    result = original ? original(handle, data) : -1;
    if (result == 0 && data)
        cotw_pad_worker_process(data);
    __atomic_sub_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    return result;
}


static int32_t video_register_hook(int32_t handle, int32_t start_index,
                                   void *const *addresses, int32_t buffer_count,
                                   const cotw_videoout_attr *attr)
{
    video_register_fn original = g_original_video_register;
    __atomic_add_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    int32_t result = original
        ? original(handle, start_index, addresses, buffer_count, attr) : -1;

    if (result == 0 && addresses && attr && start_index >= 0 &&
        buffer_count > 0 && buffer_count <= (int32_t)COTW_MAX_VIDEO_BUFFERS &&
        start_index + buffer_count <= (int32_t)COTW_MAX_VIDEO_BUFFERS &&
        g_target_mutex_ready) {
        (void)scePthreadMutexLock(&g_target_mutex);
        if (start_index == 0) {
            memset(g_video_buffers, 0, sizeof(g_video_buffers));
            g_video_buffer_count = 0;
        }
        for (int32_t i = 0; i < buffer_count; ++i)
            g_video_buffers[start_index + i] = (uintptr_t)addresses[i];
        if ((uint32_t)(start_index + buffer_count) > g_video_buffer_count)
            g_video_buffer_count = (uint32_t)(start_index + buffer_count);
        g_video_handle = handle;
        g_video_attr = *attr;
        (void)scePthreadMutexUnlock(&g_target_mutex);
    }

    __atomic_sub_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    return result;
}

static int video_buffer_matches(const cotw_pm4_target *target,
                                uint32_t display_index, uint32_t video_handle)
{
    int match = 0;
    uint32_t expected_format = 0;
    uint32_t expected_tile = 0;

    if (!target || !g_target_mutex_ready) return 0;
    (void)scePthreadMutexLock(&g_target_mutex);
    /* Known PS4 VideoOut scanout formats: A8B8G8R8_SRGB (0x80002200),
     * A8R8G8B8_SRGB (0x80000000), and A2R10G10B10_SRGB (0x88000000).
     * Match exact values; don't accept a broad mask that could alias another format. */
    if (g_video_attr.format == 0x80002200u ||
        g_video_attr.format == 0x80000000u)
        expected_format = 10u;
    else if (g_video_attr.format == 0x88000000u)
        expected_format = 9u;
    expected_tile = g_video_attr.tilingMode == 0u ? 10u : 8u;

    if (video_handle == (uint32_t)g_video_handle &&
        display_index < g_video_buffer_count &&
        g_video_buffers[display_index] == target->base_address &&
        g_video_attr.width <= target->width &&
        g_video_attr.pitchInPixel == target->width &&
        g_video_attr.height <= target->height &&
        target->height - g_video_attr.height <= 16u &&
        expected_format != 0u &&
        ((target->regs[4] >> 2) & 0x1Fu) == expected_format &&
        (target->regs[5] & 0x1Fu) == expected_tile)
        match = 1;

    (void)scePthreadMutexUnlock(&g_target_mutex);
    return match;
}

static int32_t gnm_submit_flip_hook(
    uint32_t count, void **dcb_addresses, uint32_t *dcb_sizes,
    void **ccb_addresses, uint32_t *ccb_sizes, uint32_t video_handle,
    uint32_t display_index, uint32_t flip_mode, int64_t flip_arg)
{
    cotw_pm4_scan_result scan;
    void *augmented_dcb[17];
    uint32_t augmented_sizes[17];
    void *augmented_ccb[17];
    uint32_t augmented_ccb_sizes[17];
    void **submit_dcb = dcb_addresses;
    uint32_t *submit_sizes = dcb_sizes;
    void **submit_ccb = ccb_addresses;
    uint32_t *submit_ccb_sizes = ccb_sizes;
    uint32_t submit_count = count;
    void *prepared_overlay_dcb = 0;
    int overlay_prepared = 0;

    __atomic_add_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    gnm_submit_flip_fn original = g_original_submit;

    /* Only splice when the final DCB contains a validated flip packet.
     * The flip packet is moved after the overlay shader, never submitted
     * ahead of it. The game's DCB bytes themselves remain untouched. */
    if (original && dcb_addresses && dcb_sizes && count > 0u && count <= 16u &&
        cotw_pm4_scan_submit(dcb_addresses, dcb_sizes, count, &scan) &&
        scan.has_last_slot0 &&
        video_buffer_matches(&scan.last_slot0, display_index, video_handle)) {
        uint32_t tail_offset = 0, tail_dwords = 0;
        uint32_t last = count - 1u;
        if ((dcb_sizes[last] & 3u) == 0u &&
            mapped_readable(dcb_addresses[last], dcb_sizes[last], 0) &&
            cotw_pm4_find_flip_tail((const uint32_t *)dcb_addresses[last],
                                   dcb_sizes[last] / 4u,
                                   &tail_offset, &tail_dwords)) {
            cotw_pm4_target target = scan.last_slot0;
            void *overlay_dcb = 0;
            uint32_t overlay_size = 0;

            if (g_target_mutex_ready) {
                (void)scePthreadMutexLock(&g_target_mutex);
                g_last_target = target;
                g_has_last_target = 1;
                (void)scePthreadMutexUnlock(&g_target_mutex);
            }

            if (cotw_overlay_gpu_prepare(&target, &overlay_dcb,
                                         &overlay_size) &&
                overlay_dcb && overlay_size &&
                cotw_overlay_gpu_append_tail(
                    overlay_dcb, &overlay_size,
                    (const uint8_t *)dcb_addresses[last] +
                        (size_t)tail_offset * sizeof(uint32_t),
                    tail_dwords * sizeof(uint32_t))) {
                if (cotw_overlay_splice(
                        count, dcb_addresses, dcb_sizes,
                        ccb_addresses, ccb_sizes, overlay_dcb, overlay_size,
                        tail_offset, tail_dwords,
                        augmented_dcb, augmented_sizes,
                        ccb_addresses ? augmented_ccb : 0,
                        ccb_sizes ? augmented_ccb_sizes : 0,
                        &submit_count)) {
                    submit_dcb = augmented_dcb;
                    submit_sizes = augmented_sizes;
                    if (ccb_addresses) submit_ccb = augmented_ccb;
                    if (ccb_sizes) submit_ccb_sizes = augmented_ccb_sizes;
                    prepared_overlay_dcb = overlay_dcb;
                    overlay_prepared = 1;
                } else {
                    cotw_overlay_gpu_cancel(overlay_dcb);
                }
            } else if (overlay_dcb) {
                cotw_overlay_gpu_cancel(overlay_dcb);
            }
        }
    }

    int32_t result = original
        ? original(submit_count, submit_dcb, submit_sizes, submit_ccb,
                   submit_ccb_sizes, video_handle, display_index, flip_mode,
                   flip_arg)
        : -1;
    if (overlay_prepared && result < 0)
        cotw_overlay_gpu_cancel(prepared_overlay_dcb);

    __atomic_sub_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    return result;
}

int cotw_gnm_hook_install(void)
{
    struct proc_info info;
    uintptr_t *found[COTW_MAX_GNM_IMPORTS] = {0};
    size_t found_count;
    size_t patched = 0;
    int32_t module_result = 0;
    void *gnm_export = 0;

    if (g_hook_installed) return 0;
    memset(&info, 0, sizeof(info));
    if (sys_sdk_proc_info(&info) != 0 ||
        strcmp(info.titleid, COTW_TARGET_TITLE_ID) != 0 ||
        strcmp(info.version, COTW_TARGET_VERSION) != 0 ||
        !info.base_address)
        return -1;

    /* Call the resolved export directly from the system module. A lazy PLT
     * stub saved from the game's GOT could recurse after that slot is patched. */
    if (g_gnm_module < 0) {
        g_gnm_module = (int32_t)sceKernelLoadStartModule(
            "libSceGnmDriver.sprx", 0, 0, 0, 0, &module_result);
        if (g_gnm_module < 0) return -5;
    }
    if (sceKernelDlsym(g_gnm_module, "sceGnmSubmitAndFlipCommandBuffers",
                       &gnm_export) < 0 || !gnm_export)
        return -6;
    g_original_submit = (gnm_submit_flip_fn)gnm_export;

    found_count = cotw_elf_find_import_slots(
        (void *)(uintptr_t)info.base_address, COTW_MAIN_IMAGE_SCAN_LIMIT,
        "sceGnmSubmitAndFlipCommandBuffers", found,
        COTW_MAX_GNM_IMPORTS, mapped_readable, 0);
    if (!found_count) return -2;

    if (scePthreadMutexInit(&g_target_mutex, 0, "COTWMenuTarget") != 0)
        return -3;
    g_target_mutex_ready = 1;

    for (size_t i = 0; i < found_count; ++i) {
        uintptr_t current = __atomic_load_n(found[i], __ATOMIC_ACQUIRE);
        if (!current || current == (uintptr_t)gnm_submit_flip_hook)
            continue;

        uintptr_t original = 0;
        if (patch_pointer(found[i], (uintptr_t)gnm_submit_flip_hook,
                          &original) == 0) {
            if (!original) {
                (void)restore_pointer(found[i], original);
                continue;
            }
            g_slots[patched] = found[i];
            g_originals[patched] = original;
            patched++;
        }
    }

    if (!patched) {
        g_original_submit = 0;
        (void)scePthreadMutexDestroy(&g_target_mutex);
        g_target_mutex_ready = 0;
        return -4;
    }

    g_slot_count = patched;
    g_hook_installed = 1;

    /* If the main executable imports scePadReadState directly, intercept it
     * so menu navigation can consume its controls before the game sees them. */
    {
        uintptr_t *pad_found[COTW_MAX_GNM_IMPORTS] = {0};
        size_t pad_found_count = cotw_elf_find_import_slots(
            (void *)(uintptr_t)info.base_address, COTW_MAIN_IMAGE_SCAN_LIMIT,
            "YndgXqQVV7c", pad_found, COTW_MAX_GNM_IMPORTS,
            mapped_readable, 0);
        size_t pad_patched = 0;
        void *pad_export = 0;
        if (cotw_pad_worker_resolve_read_state(&pad_export) == 0)
            g_original_pad_read = (pad_read_fn)pad_export;
        for (size_t i = 0; g_original_pad_read && i < pad_found_count; ++i) {
            uintptr_t current = __atomic_load_n(pad_found[i], __ATOMIC_ACQUIRE);
            if (!current || current == (uintptr_t)pad_read_hook)
                continue;
            uintptr_t original = 0;
            if (patch_pointer(pad_found[i], (uintptr_t)pad_read_hook,
                              &original) == 0 && original) {
                g_pad_slots[pad_patched] = pad_found[i];
                g_pad_originals[pad_patched] = original;
                pad_patched++;
            } else if (original) {
                (void)restore_pointer(pad_found[i], original);
            }
        }
        g_pad_slot_count = pad_patched;
        cotw_pad_worker_set_hook_active(pad_patched != 0);
    }

    /* Capture the game's actual scanout buffer addresses and format. The
     * overlay is only allowed to touch the buffer selected for this flip. */
    {
        int32_t video_result = 0;
        void *video_export = 0;
        if (g_video_module < 0)
            g_video_module = (int32_t)sceKernelLoadStartModule(
                "libSceVideoOut.sprx", 0, 0, 0, 0, &video_result);
        if (g_video_module >= 0 &&
            sceKernelDlsym(g_video_module, "sceVideoOutRegisterBuffers",
                           &video_export) >= 0 && video_export) {
            uintptr_t *video_found[COTW_MAX_VIDEO_IMPORTS] = {0};
            size_t video_found_count = cotw_elf_find_import_slots(
                (void *)(uintptr_t)info.base_address,
                COTW_MAIN_IMAGE_SCAN_LIMIT, "sceVideoOutRegisterBuffers",
                video_found, COTW_MAX_VIDEO_IMPORTS, mapped_readable, 0);
            g_original_video_register = (video_register_fn)video_export;
            for (size_t i = 0; i < video_found_count; ++i) {
                uintptr_t current = __atomic_load_n(video_found[i],
                                                    __ATOMIC_ACQUIRE);
                uintptr_t original = 0;
                if (!current || current == (uintptr_t)video_register_hook)
                    continue;
                if (patch_pointer(video_found[i],
                                  (uintptr_t)video_register_hook,
                                  &original) == 0 && original) {
                    g_video_slots[g_video_slot_count] = video_found[i];
                    g_video_originals[g_video_slot_count] = original;
                    g_video_slot_count++;
                } else if (original) {
                    (void)restore_pointer(video_found[i], original);
                }
                if (g_video_slot_count >= COTW_MAX_VIDEO_IMPORTS) break;
            }
        }
    }

    return (int)patched;
}

void cotw_gnm_hook_remove(void)
{
    if (!g_hook_installed) return;

    for (size_t i = 0; i < g_slot_count; ++i) {
        if (__atomic_load_n(g_slots[i], __ATOMIC_ACQUIRE) ==
            (uintptr_t)gnm_submit_flip_hook)
            (void)restore_pointer(g_slots[i], g_originals[i]);
    }
    for (size_t i = 0; i < g_pad_slot_count; ++i) {
        if (__atomic_load_n(g_pad_slots[i], __ATOMIC_ACQUIRE) ==
            (uintptr_t)pad_read_hook)
            (void)restore_pointer(g_pad_slots[i], g_pad_originals[i]);
    }
    for (size_t i = 0; i < g_video_slot_count; ++i) {
        if (__atomic_load_n(g_video_slots[i], __ATOMIC_ACQUIRE) ==
            (uintptr_t)video_register_hook)
            (void)restore_pointer(g_video_slots[i], g_video_originals[i]);
    }
    /* Let any call that entered just before the GOT restore reach its active
     * counter before waiting for all callbacks to drain. */
    sceKernelUsleep(10000);
    while (__atomic_load_n(&g_active_calls, __ATOMIC_ACQUIRE))
        sceKernelUsleep(1000);
    cotw_pad_worker_set_hook_active(0);

    g_hook_installed = 0;
    g_slot_count = 0;
    g_pad_slot_count = 0;
    g_video_slot_count = 0;
    g_original_submit = 0;
    g_original_pad_read = 0;
    g_original_video_register = 0;
    memset(g_video_buffers, 0, sizeof(g_video_buffers));
    g_video_buffer_count = 0;
    g_video_handle = -1;
    if (g_target_mutex_ready) {
        (void)scePthreadMutexDestroy(&g_target_mutex);
        g_target_mutex_ready = 0;
    }
}

int cotw_gnm_hook_get_target(cotw_pm4_target *out_target)
{
    int found;
    if (!out_target || !g_target_mutex_ready) return 0;
    (void)scePthreadMutexLock(&g_target_mutex);
    found = g_has_last_target;
    if (found) *out_target = g_last_target;
    (void)scePthreadMutexUnlock(&g_target_mutex);
    return found;
}
