#ifndef COTW_OVERLAY_CMD_H
#define COTW_OVERLAY_CMD_H

#include <stdint.h>
#include "pm4_scan.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pure PM4/descriptor builder; safe to regression-test on a host PC. */
int cotw_overlay_build_dcb(const cotw_pm4_target *target,
                           const uint8_t *palette, const uint8_t *pixels,
                           uint32_t *table, const uint32_t *shader,
                           uint32_t *dcb, uint32_t *out_size);

/* Append the GPU completion event after all commands that reference this DCB. */
int cotw_overlay_append_completion_marker(uint32_t *dcb, uint32_t *size,
                                          uint32_t capacity_bytes,
                                          volatile uint64_t *marker);

/* Append the completion EOP before the game's PrepareFlip packet so the
 * driver's required 64-dword flip packet remains at the very end of the DCB. */
int cotw_overlay_append_completion_before_tail(
    uint32_t *dcb, uint32_t *size, uint32_t capacity_bytes,
    volatile uint64_t *marker, const void *tail, uint32_t tail_bytes);

#ifdef __cplusplus
}
#endif

#endif
