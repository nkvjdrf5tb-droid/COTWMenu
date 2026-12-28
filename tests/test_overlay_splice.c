#include <assert.h>
#include <stdint.h>
#include "overlay_splice.h"

int main(void)
{
    int d0, d1, c0, c1, ov;
    void *in_dcb[2] = { &d0, &d1 };
    uint32_t in_sizes[2] = { 64u, 128u };
    void *in_ccb[2] = { &c0, &c1 };
    uint32_t in_ccb_sizes[2] = { 4u, 8u };
    void *out_dcb[17] = {0};
    uint32_t out_sizes[17] = {0};
    void *out_ccb[17] = {0};
    uint32_t out_ccb_sizes[17] = {0};
    uint32_t out_count = 0;

    assert(cotw_overlay_splice(2, in_dcb, in_sizes, in_ccb, in_ccb_sizes,
                               &ov, 512u, 8u, 24u,
                               out_dcb, out_sizes, out_ccb, out_ccb_sizes,
                               &out_count) == 1);
    assert(out_count == 3u);
    assert(out_dcb[0] == &d0 && out_sizes[0] == 64u);
    assert(out_dcb[1] == &d1 && out_sizes[1] == 32u);
    assert(out_dcb[2] == &ov && out_sizes[2] == 512u);
    assert(out_ccb[1] == &c1 && out_ccb_sizes[1] == 8u);
    assert(out_ccb[2] == 0 && out_ccb_sizes[2] == 0);
    assert(in_sizes[1] == 128u); /* Input arrays remain unchanged. */

    out_count = 0;
    assert(cotw_overlay_splice(1, &in_dcb[1], &in_sizes[1],
                               &in_ccb[1], &in_ccb_sizes[1],
                               &ov, 640u, 0u, 32u,
                               out_dcb, out_sizes, out_ccb, out_ccb_sizes,
                               &out_count) == 1);
    assert(out_count == 1u);
    assert(out_dcb[0] == &ov && out_sizes[0] == 640u);
    assert(out_ccb[0] == &c1 && out_ccb_sizes[0] == 8u);

    assert(cotw_overlay_splice(1, &in_dcb[1], &in_sizes[1],
                               &in_ccb[1], &in_ccb_sizes[1],
                               &ov, 640u, 1u, 30u,
                               out_dcb, out_sizes, out_ccb, out_ccb_sizes,
                               &out_count) == 0);

    /* A 16-DCB submit cannot grow to 17 when the flip tail is split out. */
    {
        void *many_dcb[16];
        uint32_t many_sizes[16];
        for (unsigned i = 0; i < 16; ++i) {
            many_dcb[i] = &d0;
            many_sizes[i] = 128u;
        }
        assert(cotw_overlay_splice(16, many_dcb, many_sizes, 0, 0,
                                   &ov, 512u, 8u, 24u,
                                   out_dcb, out_sizes, 0, 0,
                                   &out_count) == 0);
    }
    return 0;
}
