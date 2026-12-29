#ifndef COTW_PM4_RUNTIME_H
#define COTW_PM4_RUNTIME_H

#include <stdint.h>
#include "pm4_scan.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Runtime wrapper that validates CPU-readable mappings before scanning DCBs
 * and indirect buffers supplied by the GNM submit hook. */
int cotw_pm4_scan_submit(void *const dcb_addresses[], const uint32_t dcb_sizes[],
                         uint32_t count, cotw_pm4_scan_result *out);

#ifdef __cplusplus
}
#endif

#endif
