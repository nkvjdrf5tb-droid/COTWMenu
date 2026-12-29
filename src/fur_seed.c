#include "fur_seed.h"

uint32_t cotw_fur_roll(uint32_t seed, uint32_t total_weight)
{
    uint32_t state = seed * 0x000343FDu + 0x00269EC3u;
    uint32_t mantissa = (state >> 16) & 0x7FFFu;
    return (mantissa * total_weight) >> 15;
}

int cotw_fur_find_seed(uint32_t start_seed, uint32_t total_weight,
                       uint32_t roll_begin, uint32_t roll_end,
                       uint32_t max_attempts, uint32_t *out_seed)
{
    uint32_t seed = start_seed;
    if (!out_seed || total_weight == 0 || roll_begin >= roll_end ||
        roll_end > total_weight || max_attempts == 0)
        return 0;

    for (uint32_t i = 0; i < max_attempts; ++i, ++seed) {
        uint32_t roll = cotw_fur_roll(seed, total_weight);
        if (roll >= roll_begin && roll < roll_end) {
            *out_seed = seed;
            return 1;
        }
    }
    return 0;
}
