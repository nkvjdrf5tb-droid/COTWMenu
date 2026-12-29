#include <assert.h>
#include <stdint.h>
#include "fur_seed.h"

int main(void)
{
    uint32_t seed = 0;

    /* Known Grey Wolf table outcomes from the v02.11 population records. */
    assert(cotw_fur_roll(2403515380u, 100001u) == 50119u);
    assert(cotw_fur_roll(3379918870u, 100001u) == 49945u);
    assert(cotw_fur_roll(2885836975u, 100001u) == 49884u);

    /* In the published Grey Wolf male table, melanisticcharcoal occupies
     * [49942, 49967) when entries are accumulated in their listed order. */
    assert(cotw_fur_find_seed(1u, 100001u, 49942u, 49967u,
                              1000000u, &seed));
    assert(cotw_fur_roll(seed, 100001u) >= 49942u);
    assert(cotw_fur_roll(seed, 100001u) < 49967u);

    assert(!cotw_fur_find_seed(0u, 0u, 0u, 1u, 100u, &seed));
    assert(!cotw_fur_find_seed(0u, 100u, 50u, 50u, 100u, &seed));
    return 0;
}
