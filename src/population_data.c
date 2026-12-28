#include "population_data.h"

#include <stdint.h>
#include <stddef.h>
#include "fur_tables.h"

_Static_assert(sizeof(cotw_game_vector) == 0x20, "game vector layout");
_Static_assert(offsetof(cotw_game_vector, allocator) == 0x00, "vector allocator offset");
_Static_assert(offsetof(cotw_game_vector, begin) == 0x08, "vector begin offset");
_Static_assert(offsetof(cotw_game_vector, end) == 0x10, "vector end offset");
_Static_assert(offsetof(cotw_game_vector, capacity) == 0x18, "vector capacity offset");
_Static_assert(sizeof(cotw_animal_runtime) == 0x20, "animal runtime layout");
_Static_assert(offsetof(cotw_animal_runtime, gender) == 0x00, "animal gender offset");
_Static_assert(offsetof(cotw_animal_runtime, weight) == 0x04, "animal weight offset");
_Static_assert(offsetof(cotw_animal_runtime, score) == 0x08, "animal score offset");
_Static_assert(offsetof(cotw_animal_runtime, feature_modifiers) == 0x0C,
               "animal feature-modifier offset");
_Static_assert(offsetof(cotw_animal_runtime, is_scripted) == 0x0D,
               "animal scripted flag offset");
_Static_assert(offsetof(cotw_animal_runtime, visual_variation_seed) == 0x10,
               "animal seed offset");
_Static_assert(offsetof(cotw_animal_runtime, id) == 0x14, "animal id offset");
_Static_assert(offsetof(cotw_animal_runtime, map_x) == 0x18, "animal map X offset");
_Static_assert(offsetof(cotw_animal_runtime, map_y) == 0x1C, "animal map Y offset");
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
_Static_assert(offsetof(cotw_animal_population_runtime, initial_num_animals) == 0x4C,
               "population initial animal count offset");
_Static_assert(offsetof(cotw_animal_population_runtime, revision) == 0x50,
               "population revision offset");
_Static_assert(offsetof(cotw_animal_population_runtime, replenishment_skip_counter) == 0x78,
               "population skip-counter offset");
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
_Static_assert(offsetof(cotw_population_reserve_runtime, atypicals_cooldown_time) == 0x4C,
               "reserve atypicals cooldown offset");

static int memory_range_ok(cotw_population_memory_check_fn check,
                            const void *address, size_t bytes,
                            int writable, void *userdata)
{
    return !check || (address && bytes &&
           check(address, bytes, writable, userdata));
}

static int vector_count(const cotw_game_vector *vector, size_t stride,
                        size_t maximum, size_t *out_count,
                        cotw_population_memory_check_fn check,
                        void *userdata, int writable)
{
    uintptr_t begin, end, capacity;
    size_t bytes, count;
    if (!vector || !out_count || !stride ||
        !memory_range_ok(check, vector, sizeof(*vector), 0, userdata))
        return 0;
    begin = (uintptr_t)vector->begin;
    end = (uintptr_t)vector->end;
    capacity = (uintptr_t)vector->capacity;
    if (!begin && !end) { *out_count = 0; return 1; }
    if (!begin || !end || end < begin || capacity < end ||
        (begin & 7u) != 0u || (end - begin) % stride != 0u)
        return 0;
    bytes = (size_t)(end - begin);
    count = bytes / stride;
    if (count > maximum ||
        !memory_range_ok(check, (const void *)begin, bytes,
                         writable, userdata))
        return 0;
    *out_count = count;
    return 1;
}

size_t cotw_population_mark_great_one_wolf_checked(
    cotw_population_reserve_runtime *reserve,
    cotw_population_memory_check_fn memory_check, void *userdata)
{
    size_t population_count = 0, total_animals = 0;
    cotw_animal_runtime *candidate = 0;

    if (!reserve ||
        !memory_range_ok(memory_check, reserve, sizeof(*reserve), 0, userdata) ||
        !vector_count(&reserve->populations,
                      sizeof(cotw_animal_population_runtime),
                      256u, &population_count, memory_check, userdata, 0))
        return 0;

    cotw_animal_population_runtime *populations =
        (cotw_animal_population_runtime *)reserve->populations.begin;
    for (size_t p = 0; p < population_count; ++p) {
        cotw_animal_population_runtime *population = &populations[p];
        size_t group_count = 0;
        if (population->name_hash_id != COTW_GREY_WOLF_SPECIES_HASH)
            continue;
        if (!memory_range_ok(memory_check, population, sizeof(*population),
                             0, userdata) ||
            !vector_count(&population->groups, sizeof(cotw_animal_group_runtime),
                          2048u, &group_count, memory_check, userdata, 0))
            return 0;

        cotw_animal_group_runtime *groups =
            (cotw_animal_group_runtime *)population->groups.begin;
        for (size_t g = 0; g < group_count; ++g) {
            size_t animal_count = 0;
            if (!memory_range_ok(memory_check, &groups[g], sizeof(groups[g]),
                                 0, userdata) ||
                !vector_count(&groups[g].animals, sizeof(cotw_animal_runtime),
                              4096u, &animal_count, memory_check, userdata, 1))
                return 0;
            if (animal_count > 100000u - total_animals)
                return 0;
            total_animals += animal_count;

            cotw_animal_runtime *animals =
                (cotw_animal_runtime *)groups[g].animals.begin;
            for (size_t a = 0; a < animal_count; ++a) {
                if (animals[a].feature_modifiers & 1u)
                    return 0; /* A Great One wolf is already present. */
                if (!candidate && animals[a].gender == 1u &&
                    animals[a].feature_modifiers == 0u &&
                    animals[a].is_scripted == 0u)
                    candidate = &animals[a];
            }
        }
    }

    if (!candidate)
        return 0;
    candidate->feature_modifiers |= 1u; /* Experimental IsGreatOne/FeatureModifiers bit mapping. */
    return 1;
}

size_t cotw_population_apply_rare_fur_checked(
    cotw_population_reserve_runtime *reserve,
    cotw_population_memory_check_fn memory_check, void *userdata)
{
    size_t population_count = 0, modified = 0, total_animals = 0;
    if (!reserve ||
        !memory_range_ok(memory_check, reserve, sizeof(*reserve), 0, userdata) ||
        !vector_count(&reserve->populations,
                      sizeof(cotw_animal_population_runtime),
                      256u, &population_count, memory_check, userdata, 0))
        return 0;

    cotw_animal_population_runtime *populations =
        (cotw_animal_population_runtime *)reserve->populations.begin;
    for (size_t p = 0; p < population_count; ++p) {
        cotw_animal_population_runtime *population = &populations[p];
        size_t group_count = 0;
        if (!memory_range_ok(memory_check, population, sizeof(*population),
                             0, userdata) ||
            !vector_count(&population->groups, sizeof(cotw_animal_group_runtime),
                          2048u, &group_count, memory_check, userdata, 0))
            continue;
        cotw_animal_group_runtime *groups =
            (cotw_animal_group_runtime *)population->groups.begin;

        for (size_t g = 0; g < group_count; ++g) {
            size_t animal_count = 0;
            if (!memory_range_ok(memory_check, &groups[g], sizeof(groups[g]),
                                 0, userdata) ||
                !vector_count(&groups[g].animals, sizeof(cotw_animal_runtime),
                              4096u, &animal_count, memory_check, userdata, 1))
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
                /* Preserve feature-modified and scripted records; their
                 * appearance semantics are not mapped by the normal-fur tables. */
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

size_t cotw_population_apply_rare_fur(cotw_population_reserve_runtime *reserve)
{
    return cotw_population_apply_rare_fur_checked(reserve, 0, 0);
}
