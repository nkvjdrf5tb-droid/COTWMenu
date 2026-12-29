#include "gnm_target.h"

#include <string.h>

int cotw_gnm_target_from_pm4(const cotw_pm4_target *source,
                             GnmRenderTarget *out_target)
{
    if (!source || !out_target || !source->base_address ||
        !source->width || !source->height ||
        source->width > 0xFFFFu || source->height > 0xFFFFu)
        return 0;

    memset(out_target, 0, sizeof(*out_target));
    memcpy(out_target, source->regs, COTW_PM4_TARGET_REGS * sizeof(uint32_t));

    out_target->size.width = (uint16_t)source->width;
    out_target->size.height = (uint16_t)source->height;

    /* A frame about to be flipped must be sampled as an uncompressed color
     * target. Metadata addresses are retained for diagnostics but disabled. */
    out_target->info.fast_clear = 0;
    out_target->info.compression = 0;
    out_target->info.fmask_compression_mode = 0;
    out_target->info.dcc_enable = 0;

    return sceGnmRtGetBaseAddr(out_target) == (void *)(uintptr_t)source->base_address &&
           sceGnmRtGetPitch(out_target) == source->width &&
           sceGnmRtGetSliceSize(out_target) == source->height;
}
