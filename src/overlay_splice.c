#include "overlay_splice.h"

#include <stddef.h>

int cotw_overlay_splice(
    uint32_t count,
    void *const *input_dcb, const uint32_t *input_sizes,
    void *const *input_ccb, const uint32_t *input_ccb_sizes,
    void *overlay_dcb, uint32_t overlay_size,
    uint32_t tail_offset_dwords, uint32_t tail_dwords,
    void **output_dcb, uint32_t *output_sizes,
    void **output_ccb, uint32_t *output_ccb_sizes,
    uint32_t *output_count)
{
    uint32_t last;
    uint64_t original_dwords;

    if (!count || count > 16u || !input_dcb || !input_sizes ||
        !overlay_dcb || !overlay_size || !output_dcb || !output_sizes ||
        !output_count)
        return 0;
    if ((input_sizes[count - 1u] & 3u) != 0u || !tail_dwords)
        return 0;

    last = count - 1u;
    original_dwords = input_sizes[last] / 4u;
    if ((uint64_t)tail_offset_dwords + tail_dwords != original_dwords)
        return 0;

    if ((input_ccb && !output_ccb) || (!input_ccb && output_ccb) ||
        (input_ccb_sizes && !output_ccb_sizes) ||
        (!input_ccb_sizes && output_ccb_sizes))
        return 0;

    for (uint32_t i = 0; i < count; ++i) {
        output_dcb[i] = input_dcb[i];
        output_sizes[i] = input_sizes[i];
        if (input_ccb) output_ccb[i] = input_ccb[i];
        if (input_ccb_sizes) output_ccb_sizes[i] = input_ccb_sizes[i];
    }

    if (tail_offset_dwords) {
        if (count >= 17u) return 0;
        output_sizes[last] = tail_offset_dwords * 4u;
        output_dcb[count] = overlay_dcb;
        output_sizes[count] = overlay_size;
        if (input_ccb) output_ccb[count] = 0;
        if (input_ccb_sizes) output_ccb_sizes[count] = 0;
        *output_count = count + 1u;
    } else {
        output_dcb[last] = overlay_dcb;
        output_sizes[last] = overlay_size;
        *output_count = count;
    }

    return 1;
}
