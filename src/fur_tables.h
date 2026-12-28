#ifndef COTW_FUR_TABLES_H
#define COTW_FUR_TABLES_H
#include <stdint.h>
#include "fur_seed.h"
#ifdef __cplusplus
extern "C" {
#endif
int cotw_fur_draw(uint32_t species_hash, uint8_t gender, uint32_t seed,
                  const char **out_variant, uint32_t *out_weight,
                  uint32_t *out_total);
int cotw_fur_make_rare_seed(uint32_t species_hash, uint8_t gender,
                            uint32_t salt, uint32_t *out_seed,
                            const char **out_variant);
int cotw_fur_find_rare_seed(uint32_t species_hash, uint8_t gender,
                            uint32_t start_seed, uint32_t max_attempts,
                            uint32_t *out_seed, const char **out_variant);
int cotw_fur_find_variant_seed(uint32_t species_hash, uint8_t gender,
                               const char *variant, uint32_t start_seed,
                               uint32_t max_attempts, uint32_t *out_seed);
/* Great One fur lookup uses a separate species table. Currently populated for Grey Wolf. */
int cotw_fur_draw_great_one(uint32_t species_hash, uint8_t gender,
                            uint32_t seed, const char **out_variant,
                            uint32_t *out_weight, uint32_t *out_total);
int cotw_fur_find_great_one_variant_seed(uint32_t species_hash, uint8_t gender,
                                         const char *variant, uint32_t start_seed,
                                         uint32_t max_attempts, uint32_t *out_seed);
#ifdef __cplusplus
}
#endif
#endif
