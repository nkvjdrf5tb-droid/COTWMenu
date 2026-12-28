#include <stdint.h>
#include <stddef.h>
#include <orbis/libkernel.h>
#include "pm4_runtime.h"

#define COTW_KERNEL_PROT_CPU_READ 0x01
#define COTW_PM4_MAX_READ_BYTES (64u * 1024u * 1024u)

static int is_cpu_readable(const void *address, size_t bytes, void *userdata)
{
    uintptr_t current = (uintptr_t)address;
    uintptr_t end;
    (void)userdata;

    if (!address || !bytes || bytes > COTW_PM4_MAX_READ_BYTES ||
        current > UINTPTR_MAX - bytes)
        return 0;
    end = current + bytes;

    for (unsigned mappings = 0; current < end && mappings < 64; ++mappings) {
        void *region_start = 0;
        void *region_end = 0;
        int32_t protection = 0;
        if (sceKernelQueryMemoryProtection((void *)current, &region_start,
                                           &region_end, &protection) != 0)
            return 0;
        if ((uintptr_t)region_start > current ||
            (uintptr_t)region_end <= current ||
            !(protection & COTW_KERNEL_PROT_CPU_READ))
            return 0;
        current = (uintptr_t)region_end;
    }

    return current >= end;
}

int cotw_pm4_scan_submit(void *const dcb_addresses[], const uint32_t dcb_sizes[],
                         uint32_t count, cotw_pm4_scan_result *out)
{
    return cotw_pm4_scan(dcb_addresses, dcb_sizes, count,
                         is_cpu_readable, 0, out);
}
