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
#include "pad_worker.h"

#define COTW_TARGET_TITLE_ID "CUSA08661"
#define COTW_TARGET_VERSION "02.11"
#define COTW_MAIN_IMAGE_SCAN_LIMIT (256u * 1024u * 1024u)
#define COTW_MAX_GNM_IMPORTS 8u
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
typedef int32_t (*pad_read_fn)(int32_t, OrbisPadData *);
static pad_read_fn g_original_pad_read;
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
        scan.has_last_slot0) {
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
                for (uint32_t i = 0; i < count; ++i) {
                    augmented_dcb[i] = dcb_addresses[i];
                    augmented_sizes[i] = dcb_sizes[i];
                }

                if (ccb_addresses) {
                    for (uint32_t i = 0; i < count; ++i)
                        augmented_ccb[i] = ccb_addresses[i];
                    if (tail_offset != 0u) augmented_ccb[count] = 0;
                    submit_ccb = augmented_ccb;
                }
                if (ccb_sizes) {
                    for (uint32_t i = 0; i < count; ++i)
                        augmented_ccb_sizes[i] = ccb_sizes[i];
                    if (tail_offset != 0u) augmented_ccb_sizes[count] = 0;
                    submit_ccb_sizes = augmented_ccb_sizes;
                }

                if (tail_offset != 0u) {
                    augmented_sizes[last] = tail_offset * sizeof(uint32_t);
                    augmented_dcb[count] = overlay_dcb;
                    augmented_sizes[count] = overlay_size;
                    submit_count = count + 1u;
                } else {
                    /* The DCB consisted only of the flip packet. */
                    augmented_dcb[last] = overlay_dcb;
                    augmented_sizes[last] = overlay_size;
                }

                submit_dcb = augmented_dcb;
                submit_sizes = augmented_sizes;
                prepared_overlay_dcb = overlay_dcb;
                overlay_prepared = 1;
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
    uintptr_t first_original = 0;
    size_t patched = 0;

    if (g_hook_installed) return 0;
    memset(&info, 0, sizeof(info));
    if (sys_sdk_proc_info(&info) != 0 ||
        strcmp(info.titleid, COTW_TARGET_TITLE_ID) != 0 ||
        strcmp(info.version, COTW_TARGET_VERSION) != 0 ||
        !info.base_address)
        return -1;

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
        if (!first_original) {
            first_original = current;
            g_original_submit = (gnm_submit_flip_fn)first_original;
        }
        if (current != first_original) continue;

        uintptr_t original = 0;
        if (patch_pointer(found[i], (uintptr_t)gnm_submit_flip_hook,
                          &original) == 0) {
            if (original != first_original) {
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
            "scePadReadState", pad_found, COTW_MAX_GNM_IMPORTS,
            mapped_readable, 0);
        uintptr_t pad_first_original = 0;
        size_t pad_patched = 0;
        for (size_t i = 0; i < pad_found_count; ++i) {
            uintptr_t current = __atomic_load_n(pad_found[i], __ATOMIC_ACQUIRE);
            if (!current || current == (uintptr_t)pad_read_hook)
                continue;
            if (!pad_first_original) {
                pad_first_original = current;
                g_original_pad_read = (pad_read_fn)current;
            }
            if (current != pad_first_original) continue;
            uintptr_t original = 0;
            if (patch_pointer(pad_found[i], (uintptr_t)pad_read_hook,
                              &original) == 0) {
                if (original == pad_first_original) {
                    g_pad_slots[pad_patched] = pad_found[i];
                    g_pad_originals[pad_patched] = original;
                    pad_patched++;
                } else {
                    (void)restore_pointer(pad_found[i], original);
                }
            }
        }
        g_pad_slot_count = pad_patched;
        cotw_pad_worker_set_hook_active(pad_patched != 0);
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
    /* No callback may still be executing when the module and GPU resources
     * are released by plugin_unload. */
    while (__atomic_load_n(&g_active_calls, __ATOMIC_ACQUIRE))
        sceKernelUsleep(1000);
    cotw_pad_worker_set_hook_active(0);

    g_hook_installed = 0;
    g_slot_count = 0;
    g_pad_slot_count = 0;
    g_original_submit = 0;
    g_original_pad_read = 0;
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
