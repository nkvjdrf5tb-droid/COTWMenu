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
                           volatile uint64_t *completion_marker,
                           uint32_t *dcb, uint32_t *out_size);

#ifdef __cplusplus
}
#endif

#endif
