#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <orbis/libkernel.h>
#include <Common.h>
#include "gnm_hook.h"
#include "pm4_runtime.h"
#include "pm4_scan.h"
#include "overlay_gpu.h"
#include "overlay_splice.h"
#include "pad_worker.h"
#include "elf_imports.h"

#define COTW_TARGET_TITLE_ID "CUSA08661"
#define COTW_TARGET_VERSION "02.11"
/* Image-relative GOT RVAs from the exact CUSA08661 v02.11 EBOOT.
 * The SCE JMPREL r_offset values are already image-relative virtual
 * addresses: 0x2b36738 / 0x2b35368 / 0x2b35f60. They are validated
 * against PT_SCE_RELRO by tools/verify_eboot_offsets.py. The separate
 * on-disk file offsets are computed from PT_SCE_RELRO p_offset/p_vaddr;
 * do not translate r_offset through PT_LOAD a second time.
 * Add these RVAs directly to sys_sdk_proc_info's image base.
 * EBOOT SHA-256:
 * 9458bfd028032daad7939c024908321e7120359cf9231a0fea2c5a476c997eb2.
 */
#define COTW_GNM_SUBMIT_GOT_OFFSET 0x2b36738u
#define COTW_PAD_READ_GOT_OFFSET 0x2b35368u
#define COTW_VIDEO_REGISTER_GOT_OFFSET 0x2b35f60u

#define COTW_MAIN_IMAGE_SCAN_LIMIT (256u * 1024u * 1024u)
#define COTW_MAX_GNM_IMPORTS 8u
#define COTW_MAX_VIDEO_IMPORTS 8u
#define COTW_MAX_VIDEO_BUFFERS 16u
#define COTW_KERNEL_PROT_READ 0x01
#define COTW_KERNEL_PROT_WRITE 0x02

typedef int32_t (*gnm_submit_flip_fn)(
    uint32_t, void **, uint32_t *, void **, uint32_t *,
    uint32_t, uint32_t, uint32_t, int64_t);
typedef int32_t (*gnm_submit_fn)(
    uint32_t, void **, uint32_t *, void **, uint32_t *);
typedef int32_t (*gnm_workload_submit_fn)(
    uint64_t, uint32_t, void **, uint32_t *, void **, uint32_t *);

static uintptr_t *g_slots[COTW_MAX_GNM_IMPORTS];
static uintptr_t *g_plain_slots[COTW_MAX_GNM_IMPORTS];
static uintptr_t g_plain_originals[COTW_MAX_GNM_IMPORTS];
static size_t g_plain_slot_count;
static uintptr_t *g_workload_slots[COTW_MAX_GNM_IMPORTS];
static uintptr_t g_workload_originals[COTW_MAX_GNM_IMPORTS];
static size_t g_workload_slot_count;
static gnm_submit_fn g_original_plain_submit;
static gnm_workload_submit_fn g_original_workload_submit;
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
static cotw_pm4_target g_pending_target;
static int g_pending_target_valid;
static volatile uint64_t g_last_plain_scan_us;
static volatile uint64_t g_diag_plain_calls;
static volatile uint64_t g_diag_plain_scan_ok;
static volatile uint64_t g_diag_target_base;
static volatile uint64_t g_diag_video_base;
static volatile uint64_t g_diag_target_dims;
static volatile uint64_t g_diag_video_dims;
static volatile uint64_t g_diag_target_format;
static volatile uint64_t g_diag_video_format;
static volatile uint32_t g_diag_display_index;
static volatile uint32_t g_diag_video_handle;

/* Low-rate runtime evidence for the overlay path. The controller log proves
 * the chord is seen; this file identifies which GPU/flip gate is next failing. */
static volatile uint64_t g_diag_flip_calls;
static volatile uint64_t g_diag_scan_ok;
static volatile uint64_t g_diag_video_ok;
static volatile uint64_t g_diag_tail_ok;
static volatile uint64_t g_diag_prepare_ok;
static volatile uint64_t g_diag_splice_ok;
static volatile uint64_t g_diag_present_ok;
static volatile uint64_t g_diag_last_us;

static void render_diag_maybe(void)
{
    uint64_t now = sceKernelGetProcessTime();
    uint64_t last = __atomic_load_n(&g_diag_last_us, __ATOMIC_ACQUIRE);
    char status[1024];
    int32_t fd;
    if (now < last || now - last < 2000000u ||
        !__atomic_compare_exchange_n(&g_diag_last_us, &last, now, 0,
                                     __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return;

    (void)snprintf(status, sizeof(status),
        "plain_hook_slots=%u\nworkload_hook_slots=%u\nplain_calls=%llu\nplain_scan_ok=%llu\n"
        "flip_calls=%llu\nscan_ok=%llu\nvideo_match=%llu\n"
        "flip_tail=%llu\ngpu_prepare=%llu\nsplice_ok=%llu\n"
        "present_ok=%llu\ntarget_base=0x%llx\nvideo_base=0x%llx\n"
        "target_dims=0x%llx\nvideo_dims=0x%llx\n"
        "target_format=0x%llx\nvideo_format=0x%llx\n"
        "display_index=%u\nvideo_handle=%u\n",
        (unsigned)g_plain_slot_count,
        (unsigned)g_workload_slot_count,
        (unsigned long long)__atomic_load_n(&g_diag_plain_calls, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_plain_scan_ok, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_flip_calls, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_scan_ok, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_video_ok, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_tail_ok, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_prepare_ok, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_splice_ok, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_present_ok, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_target_base, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_video_base, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_target_dims, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_video_dims, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_target_format, __ATOMIC_ACQUIRE),
        (unsigned long long)__atomic_load_n(&g_diag_video_format, __ATOMIC_ACQUIRE),
        (unsigned)__atomic_load_n(&g_diag_display_index, __ATOMIC_ACQUIRE),
        (unsigned)__atomic_load_n(&g_diag_video_handle, __ATOMIC_ACQUIRE));
    fd = sceKernelOpen("/data/GoldHEN/COTWMenu_render.txt",
                       0x200 | 0x001 | 0x400, 0777);
    if (fd >= 0) {
        (void)sceKernelWrite(fd, status, strlen(status));
        sceKernelClose(fd);
    }
}

/* remainder intentionally retained verbatim below by the replacement patch */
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

    if (!slot || !original ||
        ((uintptr_t)slot & (sizeof(uintptr_t) - 1u)))
        return -1;
    if (sceKernelQueryMemoryProtection(slot, &region_start, &region_end,
                                       &old_protection) != 0)
        return -2;
    if ((uintptr_t)region_start > (uintptr_t)slot ||
        (uintptr_t)region_end < (uintptr_t)slot + sizeof(uintptr_t))
        return -3;

    writable_protection = old_protection | COTW_KERNEL_PROT_WRITE;
    /* Use the queried VM region bounds: PS4 mprotect requires a page-aligned
     * address and length, and these bounds are supplied by the kernel. */
    if (writable_protection != old_protection &&
        sceKernelMprotect(region_start, (size_t)((uintptr_t)region_end - (uintptr_t)region_start), writable_protection) < 0)
        return -4;

    *original = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    __atomic_store_n(slot, replacement, __ATOMIC_RELEASE);

    if (writable_protection != old_protection)
        (void)sceKernelMprotect(region_start, (size_t)((uintptr_t)region_end - (uintptr_t)region_start), old_protection);
    return 0;
}

static int restore_pointer(uintptr_t *slot, uintptr_t replacement)
{
    void *region_start = 0;
    void *region_end = 0;
    int32_t old_protection = 0;
    int32_t writable_protection;

    if (!slot ||
        sceKernelQueryMemoryProtection(slot, &region_start, &region_end,
                                       &old_protection) != 0)
        return -1;
    if ((uintptr_t)region_start > (uintptr_t)slot ||
        (uintptr_t)region_end < (uintptr_t)slot + sizeof(uintptr_t))
        return -2;

    writable_protection = old_protection | COTW_KERNEL_PROT_WRITE;
    if (writable_protection != old_protection &&
        sceKernelMprotect(region_start, (size_t)((uintptr_t)region_end - (uintptr_t)region_start), writable_protection) < 0)
        return -3;

    __atomic_store_n(slot, replacement, __ATOMIC_RELEASE);

    if (writable_protection != old_protection)
        (void)sceKernelMprotect(region_start, (size_t)((uintptr_t)region_end - (uintptr_t)region_start), old_protection);
    return 0;
}

/* Observe the game's ordinary render submits. Many engines submit scene
 * rendering separately from the final flip call, so the flip DCB itself can
 * contain only PrepareFlip and no render-target registers. Keep this observer
 * read-only and scan at most once per ~12 ms while the menu is open. */
static void observe_plain_submit(uint32_t count, void **dcb_addresses,
                                 uint32_t *dcb_sizes, void **ccb_addresses,
                                 uint32_t *ccb_sizes)
{
    __atomic_add_fetch(&g_diag_plain_calls, 1u, __ATOMIC_RELAXED);
    if (!cotw_pad_worker_menu_visible() || !dcb_addresses || !dcb_sizes ||
        count == 0u || count > 16u ||
        ((ccb_addresses == 0) != (ccb_sizes == 0)))
        return;

    uint64_t now = sceKernelGetProcessTime();
    uint64_t last = __atomic_load_n(&g_last_plain_scan_us, __ATOMIC_ACQUIRE);
    int pending = 0;
    if (g_target_mutex_ready) {
        (void)scePthreadMutexLock(&g_target_mutex);
        pending = g_pending_target_valid;
        (void)scePthreadMutexUnlock(&g_target_mutex);
    }
    if (!pending && now >= last && now - last >= 12000u &&
        __atomic_compare_exchange_n(&g_last_plain_scan_us, &last, now, 0,
                                    __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        cotw_pm4_scan_result scan;
        if (cotw_pm4_scan_submit(dcb_addresses, dcb_sizes, count, &scan)) {
            cotw_pm4_target target = scan.has_last_slot0
                ? scan.last_slot0 : scan.largest;
            if (target.base_address && g_target_mutex_ready) {
                (void)scePthreadMutexLock(&g_target_mutex);
                g_pending_target = target;
                g_pending_target_valid = 1;
                (void)scePthreadMutexUnlock(&g_target_mutex);
                __atomic_add_fetch(&g_diag_plain_scan_ok, 1u, __ATOMIC_RELAXED);
            }
        }
    }
}

static int32_t gnm_plain_submit_hook(
    uint32_t count, void **dcb_addresses, uint32_t *dcb_sizes,
    void **ccb_addresses, uint32_t *ccb_sizes)
{
    gnm_submit_fn original = g_original_plain_submit;
    __atomic_add_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    if (original)
        observe_plain_submit(count, dcb_addresses, dcb_sizes,
                             ccb_addresses, ccb_sizes);
    int32_t result = original
        ? original(count, dcb_addresses, dcb_sizes, ccb_addresses, ccb_sizes)
        : -1;
    __atomic_sub_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    return result;
}

static int32_t gnm_workload_submit_hook(
    uint64_t workload, uint32_t count, void **dcb_addresses,
    uint32_t *dcb_sizes, void **ccb_addresses, uint32_t *ccb_sizes)
{
    gnm_workload_submit_fn original = g_original_workload_submit;
    __atomic_add_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    if (original)
        observe_plain_submit(count, dcb_addresses, dcb_sizes,
                             ccb_addresses, ccb_sizes);
    int32_t result = original
        ? original(workload, count, dcb_addresses, dcb_sizes,
                   ccb_addresses, ccb_sizes)
        : -1;
    __atomic_sub_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    return result;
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

    if (!target || !g_target_mutex_ready) return 0;
    (void)scePthreadMutexLock(&g_target_mutex);
    __atomic_store_n(&g_diag_target_base, target->base_address, __ATOMIC_RELEASE);
    __atomic_store_n(&g_diag_video_base,
        display_index < g_video_buffer_count ? g_video_buffers[display_index] : 0,
        __ATOMIC_RELEASE);
    __atomic_store_n(&g_diag_target_dims,
        ((uint64_t)target->height << 32) | target->width, __ATOMIC_RELEASE);
    __atomic_store_n(&g_diag_video_dims,
        ((uint64_t)g_video_attr.height << 32) | g_video_attr.width,
        __ATOMIC_RELEASE);
    __atomic_store_n(&g_diag_target_format, target->regs[4], __ATOMIC_RELEASE);
    __atomic_store_n(&g_diag_video_format, g_video_attr.format, __ATOMIC_RELEASE);
    __atomic_store_n(&g_diag_display_index, display_index, __ATOMIC_RELEASE);
    __atomic_store_n(&g_diag_video_handle, video_handle, __ATOMIC_RELEASE);
    /* Known PS4 VideoOut scanout formats: A8B8G8R8_SRGB (0x80002200),
     * A8R8G8B8_SRGB (0x80000000), and A2R10G10B10_SRGB (0x88000000).
     * Match exact values; don't accept a broad mask that could alias another format. */
    if (g_video_attr.format == 0x80002200u ||
        g_video_attr.format == 0x80000000u)
        expected_format = 10u;
    else if (g_video_attr.format == 0x88000000u)
        expected_format = 9u;

    if (video_handle == (uint32_t)g_video_handle &&
        display_index < g_video_buffer_count &&
        g_video_buffers[display_index] == target->base_address &&
        g_video_attr.width <= target->width &&
        g_video_attr.pitchInPixel == target->width &&
        g_video_attr.height <= target->height &&
        target->height - g_video_attr.height <= 16u &&
        expected_format != 0u &&
        ((target->regs[4] >> 2) & 0x1Fu) == expected_format)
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
    int scan_ok = 0;
    int have_target = 0;
    int video_ok = 0;
    cotw_pm4_target target;
    memset(&target, 0, sizeof(target));
    __atomic_add_fetch(&g_diag_flip_calls, 1u, __ATOMIC_RELAXED);

    /* Count each validated gate separately so a missing frame can be traced
     * without guessing whether command scanning or scanout matching failed. */
    /* Restrict PM4 inspection to the known flip mode. Scanning other
     * synchronization modes adds work to ordinary submits and can stall the
     * game's render thread. Unmatched modes are forwarded untouched. */
    /* The menu renderer is dormant during normal gameplay. Avoid walking
     * game command buffers on every submit unless the user opened the menu. */
    if (original && cotw_pad_worker_menu_visible() && flip_mode == 1u &&
        dcb_addresses && dcb_sizes &&
        ((ccb_addresses == 0) == (ccb_sizes == 0)) &&
        count > 0u && count <= 16u) {
        scan_ok = cotw_pm4_scan_submit(dcb_addresses, dcb_sizes, count, &scan);
        if (scan_ok)
            __atomic_add_fetch(&g_diag_scan_ok, 1u, __ATOMIC_RELAXED);
        if (scan_ok) {
            target = scan.has_last_slot0 ? scan.last_slot0 : scan.largest;
            have_target = target.base_address != 0;
        }
    }

    /* If this flip DCB has no scene target, use the most recent read-only
     * capture from the game's ordinary render submit. Consume it once so a
     * stale backbuffer is never reused for a later display index. */
    if (original && cotw_pad_worker_menu_visible() && g_target_mutex_ready) {
        (void)scePthreadMutexLock(&g_target_mutex);
        if (!have_target && g_pending_target_valid) {
            target = g_pending_target;
            have_target = 1;
        }
        /* A pending capture belongs to this flip only, whether the flip DCB
         * supplied a newer target or the observer supplied the fallback. */
        g_pending_target_valid = 0;
        (void)scePthreadMutexUnlock(&g_target_mutex);
    }

    if (have_target) {
        video_ok = video_buffer_matches(&target, display_index, video_handle);
        if (video_ok)
            __atomic_add_fetch(&g_diag_video_ok, 1u, __ATOMIC_RELAXED);
    }

    /* Only splice when the final DCB contains a validated flip packet.
     * The flip packet is moved after the overlay shader, never submitted
     * ahead of it. The game's DCB bytes themselves remain untouched. */
    if (original && have_target && video_ok) {
        uint32_t tail_offset = 0, tail_dwords = 0;
        uint32_t last = count - 1u;
        if ((dcb_sizes[last] & 3u) == 0u &&
            mapped_readable(dcb_addresses[last], dcb_sizes[last], 0) &&
            cotw_pm4_find_flip_tail((const uint32_t *)dcb_addresses[last],
                                   dcb_sizes[last] / 4u,
                                   &tail_offset, &tail_dwords)) {
            __atomic_add_fetch(&g_diag_tail_ok, 1u, __ATOMIC_RELAXED);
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
                overlay_dcb && overlay_size) {
                __atomic_add_fetch(&g_diag_prepare_ok, 1u, __ATOMIC_RELAXED);
            }
            if (overlay_dcb && overlay_size &&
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
                    __atomic_add_fetch(&g_diag_splice_ok, 1u, __ATOMIC_RELAXED);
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
    else if (overlay_prepared && result == 0) {
        cotw_overlay_gpu_note_presented();
        __atomic_add_fetch(&g_diag_present_ok, 1u, __ATOMIC_RELAXED);
    }
    render_diag_maybe();

    __atomic_sub_fetch(&g_active_calls, 1u, __ATOMIC_ACQ_REL);
    return result;
}

int cotw_gnm_hook_install(void)
{
    struct proc_info info;
    uintptr_t *gnm_slot;
    uintptr_t gnm_original = 0;
    size_t patched = 0;
    int pad_hooked = 0;
    int32_t module_result = 0;
    void *gnm_export = 0;

    if (g_hook_installed)
        return 1 | (g_pad_slot_count ? 2 : 0) |
               (g_video_slot_count ? 4 : 0);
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

    if (info.base_address > UINTPTR_MAX - COTW_GNM_SUBMIT_GOT_OFFSET)
        return -2;
    gnm_slot = (uintptr_t *)(info.base_address + COTW_GNM_SUBMIT_GOT_OFFSET);
    if (!mapped_readable(gnm_slot, sizeof(*gnm_slot), 0) ||
        __atomic_load_n(gnm_slot, __ATOMIC_ACQUIRE) != (uintptr_t)gnm_export)
        return -2;

    if (scePthreadMutexInit(&g_target_mutex, 0, "COTWMenuTarget") != 0)
        return -3;
    g_target_mutex_ready = 1;

    if (patch_pointer(gnm_slot, (uintptr_t)gnm_submit_flip_hook,
                      &gnm_original) != 0 || gnm_original != (uintptr_t)gnm_export) {
        if (gnm_original) (void)restore_pointer(gnm_slot, gnm_original);
        g_original_submit = 0;
        (void)scePthreadMutexDestroy(&g_target_mutex);
        g_target_mutex_ready = 0;
        return -4;
    }
    g_slots[0] = gnm_slot;
    g_originals[0] = gnm_original;
    patched = 1;
    g_slot_count = patched;
    g_hook_installed = 1;

    /* Resolve the plain-submit export and discover its import slots from the
     * version-matched main ELF instead of guessing another hard-coded RVA. */
    {
        void *plain_export = 0;
        uintptr_t *found_slots[COTW_MAX_GNM_IMPORTS] = {0};
        if (sceKernelDlsym(g_gnm_module, "sceGnmSubmitCommandBuffers",
                           &plain_export) >= 0 && plain_export) {
            /* Publish the direct system export before patching any import slot:
             * a game thread may enter the observer immediately after a store. */
            g_original_plain_submit = (gnm_submit_fn)plain_export;
            size_t found = cotw_elf_find_import_slots(
                (void *)info.base_address, COTW_MAIN_IMAGE_SCAN_LIMIT,
                "sceGnmSubmitCommandBuffers", found_slots,
                COTW_MAX_GNM_IMPORTS, mapped_readable, 0);
            for (size_t i = 0; i < found; ++i) {
                uintptr_t original = 0;
                if (mapped_readable(found_slots[i], sizeof(uintptr_t), 0) &&
                    __atomic_load_n(found_slots[i], __ATOMIC_ACQUIRE) ==
                        (uintptr_t)plain_export &&
                    patch_pointer(found_slots[i], (uintptr_t)gnm_plain_submit_hook,
                                  &original) == 0 &&
                    original == (uintptr_t)plain_export) {
                    g_plain_slots[g_plain_slot_count] = found_slots[i];
                    g_plain_originals[g_plain_slot_count] = original;
                    ++g_plain_slot_count;
                } else if (original) {
                    (void)restore_pointer(found_slots[i], original);
                }
            }
        }
    }

    /* Some engines route their ordinary rendering through the workload
     * variant; observe that path too when the retail executable imports it. */
    {
        void *workload_export = 0;
        uintptr_t *found_slots[COTW_MAX_GNM_IMPORTS] = {0};
        if (sceKernelDlsym(g_gnm_module, "sceGnmSubmitCommandBuffersForWorkload",
                           &workload_export) >= 0 && workload_export) {
            g_original_workload_submit =
                (gnm_workload_submit_fn)workload_export;
            size_t found = cotw_elf_find_import_slots(
                (void *)info.base_address, COTW_MAIN_IMAGE_SCAN_LIMIT,
                "sceGnmSubmitCommandBuffersForWorkload", found_slots,
                COTW_MAX_GNM_IMPORTS, mapped_readable, 0);
            for (size_t i = 0; i < found; ++i) {
                uintptr_t original = 0;
                if (mapped_readable(found_slots[i], sizeof(uintptr_t), 0) &&
                    __atomic_load_n(found_slots[i], __ATOMIC_ACQUIRE) ==
                        (uintptr_t)workload_export &&
                    patch_pointer(found_slots[i],
                                  (uintptr_t)gnm_workload_submit_hook,
                                  &original) == 0 &&
                    original == (uintptr_t)workload_export) {
                    g_workload_slots[g_workload_slot_count] = found_slots[i];
                    g_workload_originals[g_workload_slot_count] = original;
                    ++g_workload_slot_count;
                } else if (original) {
                    (void)restore_pointer(found_slots[i], original);
                }
            }
        }
    }

    /* If the main executable imports scePadReadState directly, intercept it
     * so menu navigation can consume its controls before the game sees them. */
    {
        size_t pad_patched = 0;
        void *pad_export = 0;
        if (cotw_pad_worker_resolve_read_state(&pad_export) == 0 && pad_export &&
            info.base_address <= UINTPTR_MAX - COTW_PAD_READ_GOT_OFFSET) {
            uintptr_t *pad_slot =
                (uintptr_t *)(info.base_address + COTW_PAD_READ_GOT_OFFSET);
            uintptr_t original = 0;
            if (mapped_readable(pad_slot, sizeof(*pad_slot), 0) &&
                __atomic_load_n(pad_slot, __ATOMIC_ACQUIRE) == (uintptr_t)pad_export &&
                patch_pointer(pad_slot, (uintptr_t)pad_read_hook, &original) == 0 &&
                original == (uintptr_t)pad_export) {
                g_pad_slots[0] = pad_slot;
                g_pad_originals[0] = original;
                pad_patched = 1;
            } else if (original) {
                (void)restore_pointer(pad_slot, original);
            }
            if (pad_patched) g_original_pad_read = (pad_read_fn)pad_export;
        }
        g_pad_slot_count = pad_patched;
        pad_hooked = pad_patched != 0;
        cotw_pad_worker_set_hook_active(pad_hooked);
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
            g_original_video_register = (video_register_fn)video_export;
            if (info.base_address <= UINTPTR_MAX - COTW_VIDEO_REGISTER_GOT_OFFSET) {
                uintptr_t *video_slot =
                    (uintptr_t *)(info.base_address + COTW_VIDEO_REGISTER_GOT_OFFSET);
                uintptr_t original = 0;
                if (mapped_readable(video_slot, sizeof(*video_slot), 0) &&
                    __atomic_load_n(video_slot, __ATOMIC_ACQUIRE) == (uintptr_t)video_export &&
                    patch_pointer(video_slot, (uintptr_t)video_register_hook,
                                  &original) == 0 && original == (uintptr_t)video_export) {
                    g_video_slots[0] = video_slot;
                    g_video_originals[0] = original;
                    g_video_slot_count = 1;
                } else if (original) {
                    (void)restore_pointer(video_slot, original);
                }
            }
        }
    }

    return (int)patched | (pad_hooked ? 2 : 0) |
           (g_video_slot_count ? 4 : 0);
}

void cotw_gnm_hook_remove(void)
{
    if (!g_hook_installed) return;

    for (size_t i = 0; i < g_slot_count; ++i) {
        if (__atomic_load_n(g_slots[i], __ATOMIC_ACQUIRE) ==
            (uintptr_t)gnm_submit_flip_hook)
            (void)restore_pointer(g_slots[i], g_originals[i]);
    }
    for (size_t i = 0; i < g_plain_slot_count; ++i) {
        if (__atomic_load_n(g_plain_slots[i], __ATOMIC_ACQUIRE) ==
            (uintptr_t)gnm_plain_submit_hook)
            (void)restore_pointer(g_plain_slots[i], g_plain_originals[i]);
    }
    for (size_t i = 0; i < g_workload_slot_count; ++i) {
        if (__atomic_load_n(g_workload_slots[i], __ATOMIC_ACQUIRE) ==
            (uintptr_t)gnm_workload_submit_hook)
            (void)restore_pointer(g_workload_slots[i], g_workload_originals[i]);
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
    g_plain_slot_count = 0;
    g_workload_slot_count = 0;
    g_pad_slot_count = 0;
    g_video_slot_count = 0;
    g_original_submit = 0;
    g_original_plain_submit = 0;
    g_original_workload_submit = 0;
    g_pending_target_valid = 0;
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
