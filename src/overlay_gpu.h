#ifndef COTW_OVERLAY_GPU_H
#define COTW_OVERLAY_GPU_H

#include <stddef.h>
#include <stdint.h>
#include "pm4_scan.h"

#ifdef __cplusplus
extern "C" {
#endif

int cotw_overlay_gpu_init(void);
void cotw_overlay_gpu_note_presented(void);
int cotw_overlay_gpu_is_presented_recently(void);
void cotw_overlay_gpu_shutdown(void);
void cotw_overlay_gpu_cancel(void *dcb);
int cotw_overlay_gpu_append_tail(void *dcb, uint32_t *size,
                                 const void *tail, uint32_t tail_bytes);

/* Called by the GNM flip hook. Returns 1 when an overlay DCB was prepared. */
int cotw_overlay_gpu_prepare(const cotw_pm4_target *target,
                             void **out_dcb, uint32_t *out_size);

#ifdef __cplusplus
}
#endif

#endif
