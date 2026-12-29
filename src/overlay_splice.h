#ifndef COTW_OVERLAY_SPLICE_H
#define COTW_OVERLAY_SPLICE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Build local submit arrays with the original flip tail moved into overlay_dcb.
 * The input arrays and their DCB bytes are never modified. */
int cotw_overlay_splice(
    uint32_t count,
    void *const *input_dcb, const uint32_t *input_sizes,
    void *const *input_ccb, const uint32_t *input_ccb_sizes,
    void *overlay_dcb, uint32_t overlay_size,
    uint32_t tail_offset_dwords, uint32_t tail_dwords,
    void **output_dcb, uint32_t *output_sizes,
    void **output_ccb, uint32_t *output_ccb_sizes,
    uint32_t *output_count);

#ifdef __cplusplus
}
#endif

#endif
