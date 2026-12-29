#ifndef COTW_FUR_SEED_H
#define COTW_FUR_SEED_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Exact one-step MSVC LCG roll used by the COTW fur-variation lookup. */
uint32_t cotw_fur_roll(uint32_t seed, uint32_t total_weight);

/* Find a seed whose roll falls in [roll_begin, roll_end). */
int cotw_fur_find_seed(uint32_t start_seed, uint32_t total_weight,
                       uint32_t roll_begin, uint32_t roll_end,
                       uint32_t max_attempts, uint32_t *out_seed);

#ifdef __cplusplus
}
#endif

#endif
