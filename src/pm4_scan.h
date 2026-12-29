#ifndef COTW_PM4_SCAN_H
#define COTW_PM4_SCAN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define COTW_PM4_TARGET_REGS 14
#define COTW_PM4_MAX_TARGETS 8

typedef struct cotw_pm4_target {
    uint32_t regs[COTW_PM4_TARGET_REGS];
    uint64_t base_address;
    uint32_t width;
    uint32_t height;
    uint32_t slot;
    uint64_t area;
} cotw_pm4_target;

typedef int (*cotw_pm4_readable_fn)(const void *address, size_t bytes,
                                    void *userdata);

typedef struct cotw_pm4_scan_result {
    cotw_pm4_target largest;
    cotw_pm4_target last_slot0;
    uint32_t packets;
    uint32_t draws;
    uint32_t chains;
    uint32_t context_writes;
    uint32_t target_writes;
    uint32_t rejected_targets;
    uint8_t has_largest;
    uint8_t has_last_slot0;
} cotw_pm4_scan_result;

/* Scans GNM PM4 DCBs. Sizes are bytes, as used by sceGnmSubmit*. */
int cotw_pm4_scan(void *const dcb_addresses[], const uint32_t dcb_sizes[],
                 uint32_t count, cotw_pm4_readable_fn readable,
                 void *userdata, cotw_pm4_scan_result *out);

/* Clears compression/fast-clear flags before a captured target is rebound. */
void cotw_pm4_target_disable_compression(cotw_pm4_target *target);

/* Finds the final VideoOut flip packet at the end of a DCB. */
int cotw_pm4_find_flip_tail(const uint32_t *dcb, uint32_t dword_count,
                            uint32_t *tail_offset, uint32_t *tail_dwords);

#ifdef __cplusplus
}
#endif

#endif
