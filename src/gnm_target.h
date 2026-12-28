#ifndef COTW_GNM_TARGET_H
#define COTW_GNM_TARGET_H

#include "pm4_scan.h"
#include <gnm.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Rebuilds the OpenGNM target descriptor from the captured PM4 register image.
 * Returns zero if dimensions/base are inconsistent. */
int cotw_gnm_target_from_pm4(const cotw_pm4_target *source,
                             GnmRenderTarget *out_target);

#ifdef __cplusplus
}
#endif

#endif
