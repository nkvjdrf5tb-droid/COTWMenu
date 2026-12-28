#include "population_data.h"

#include <stdint.h>
#include <stddef.h>
#include "fur_tables.h"

_Static_assert(sizeof(cotw_game_vector) == 0x20, "game vector layout");
_Static_assert(sizeof(cotw_animal_runtime) == 0x20, "animal runtime layout");
_Static_assert(offsetof(cotw_animal_runtime, visual_variation_seed) == 0x10,
               "animal seed offset");
_Static_assert(sizeof(cotw_animal_group_runtime) == 0x50, "group runtime layout");
_Static_assert(offsetof(cotw_animal_group_runtime, need_zone_path_guids) == 0x08,
               "group need-zone vector offset");
_Static_assert(offsetof(cotw_animal_group_runtime, animals) == 0x28,
               "group animals vector offset");
_Static_assert(offsetof(cotw_animal_group_runtime, id) == 0x48,
               "group id offset");
_Static_assert(sizeof(cotw_animal_population_runtime) == 0xA0,
               "population runtime stride");
_Static_assert(offsetof(cotw_animal_population_runtime, groups) == 0x08,
               "population groups vector offset");
_Static_assert(offsetof(cotw_animal_population_runtime, repopulate_data) == 0x28,
               "population repopulate vector offset");
_Static_assert(offsetof(cotw_animal_population_runtime, initial_total_score) == 0x48,
               "population initial score offset");
_Static_assert(offsetof(cotw_animal_population_runtime, group_to_warren_id) == 0x58,
               "population warren vector offset");
_Static_assert(offsetof(cotw_animal_population_runtime, conditions_fulfilled) == 0x80,
               "population conditions vector offset");
_Static_assert(sizeof(cotw_population_reserve_runtime) == 0x50,
               "reserve runtime layout");
_Static_assert(offsetof(cotw_population_reserve_runtime, populations) == 0x08,
               "reserve populations vector offset");
_Static_assert(offsetof(cotw_population_reserve_runtime, hunting_pressure_map) == 0x28,
               "reserve hunting-pressure vector offset");
_Static_assert(offsetof(cotw_population_reserve_runtime, reserve_seed) == 0x48,
               "reserve seed offset");

static int vector_count(const cotw_game_vector *vector, size_t stride,
                        size_t maximum, size_t *out_count)
{
    uintptr_t begin, end, capacity;
    size_t bytes, count;
    if (!vector || !out_count || !stride) return 0;
    begin = (uintptr_t)vector->begin;
    end = (uintptr_t)vector->end;
    capacity = (uintptr_t)vector->capacity;
    if (!begin && !end) { *out_count = 0; return 1; }
    if (!begin || !end || end < begin || capacity < end ||
        (begin & 7u) != 0u || (end - begin) % stride != 0u)
        return 0;
    bytes = (size_t)(end - begin);
    count = bytes / stride;
    if (count > maximum) return 0;
    *out_count = count;
    return 1;
}

size_t cotw_population_apply_rare_fur(cotw_population_reserve_runtime *reserve)
{
    size_t population_count = 0, modified = 0, total_animals = 0;
    if (!reserve || !vector_count(&reserve->populations,
                                  sizeof(cotw_animal_population_runtime),
                                  256u, &population_count))
        return 0;

    cotw_animal_population_runtime *populations =
        (cotw_animal_population_runtime *)reserve->populations.begin;
    for (size_t p = 0; p < population_count; ++p) {
        cotw_animal_population_runtime *population = &populations[p];
        size_t group_count = 0;
        if (!vector_count(&population->groups, sizeof(cotw_animal_group_runtime),
                          2048u, &group_count))
            continue;
        cotw_animal_group_runtime *groups =
            (cotw_animal_group_runtime *)population->groups.begin;

        for (size_t g = 0; g < group_count; ++g) {
            size_t animal_count = 0;
            if (!vector_count(&groups[g].animals, sizeof(cotw_animal_runtime),
                              4096u, &animal_count))
                continue;
            if (animal_count > 100000u - total_animals)
                return modified;
            total_animals += animal_count;
            cotw_animal_runtime *animals =
                (cotw_animal_runtime *)groups[g].animals.begin;

            for (size_t a = 0; a < animal_count; ++a) {
                const char *variant = 0;
                uint32_t weight = 0, total = 0, replacement = 0;
                uint32_t salt;
                /* Preserve Great Ones and scripted animals: they use separate
                 * appearance tables and must never receive a normal-fur seed. */
                if (animals[a].feature_modifiers != 0u ||
                    animals[a].is_scripted != 0u)
                    continue;
                if (cotw_fur_draw(population->name_hash_id, animals[a].gender,
                                  animals[a].visual_variation_seed,
                                  &variant, &weight, &total) &&
                    (uint64_t)weight * 100u <= total)
                    continue;

                salt = animals[a].visual_variation_seed ^
                       (animals[a].id * 0x9E3779B9u) ^
                       population->name_hash_id;
                if (cotw_fur_make_rare_seed(population->name_hash_id,
                        animals[a].gender, salt, &replacement, 0)) {
                    animals[a].visual_variation_seed = replacement;
                    ++modified;
                }
            }
        }
    }
    return modified;
}

size_t cotw_population_apply_great_one_fur(
    cotw_population_reserve_runtime *reserve, uint32_t species_hash,
    uint8_t gender, const char *variant, uint32_t start_seed,
    uint32_t max_attempts)
{
    size_t population_count = 0, modified = 0, total_animals = 0;
    uint32_t replacement_seed = 0;

    if (!reserve || !variant ||
        !cotw_fur_find_great_one_variant_seed(species_hash, gender, variant,
                                               start_seed, max_attempts,
                                               &replacement_seed) ||
        !vector_count(&reserve->populations,
                      sizeof(cotw_animal_population_runtime),
                      256u, &population_count))
        return 0;

    cotw_animal_population_runtime *populations =
        (cotw_animal_population_runtime *)reserve->populations.begin;
    for (size_t p = 0; p < population_count; ++p) {
        cotw_animal_population_runtime *population = &populations[p];
        if (population->name_hash_id != species_hash) continue;

        size_t group_count = 0;
        if (!vector_count(&population->groups, sizeof(cotw_animal_group_runtime),
                          2048u, &group_count))
            continue;
        cotw_animal_group_runtime *groups =
            (cotw_animal_group_runtime *)population->groups.begin;

        for (size_t g = 0; g < group_count; ++g) {
            size_t animal_count = 0;
            if (!vector_count(&groups[g].animals, sizeof(cotw_animal_runtime),
                              4096u, &animal_count))
                continue;
            if (animal_count > 100000u - total_animals)
                return modified;
            total_animals += animal_count;
            cotw_animal_runtime *animals =
                (cotw_animal_runtime *)groups[g].animals.begin;

            for (size_t a = 0; a < animal_count; ++a) {
                if (animals[a].gender != gender ||
                    !(animals[a].feature_modifiers & 1u) ||
                    animals[a].is_scripted)
                    continue;
                if (animals[a].visual_variation_seed != replacement_seed) {
                    animals[a].visual_variation_seed = replacement_seed;
                    ++modified;
                }
            }
        }
    }
    return modified;
}
