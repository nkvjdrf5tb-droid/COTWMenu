#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "population_data.h"
#include "fur_tables.h"

static int deny_writes(const void *address, size_t bytes, int writable,
                       void *userdata)
{
    (void)address;
    (void)bytes;
    (void)userdata;
    return !writable;
}

int main(void)
{
    cotw_population_reserve_runtime reserve;
    cotw_animal_population_runtime population;
    cotw_animal_group_runtime group;
    cotw_animal_runtime animals[5];
    const char *variant = 0;
    uint32_t weight = 0, total = 0;
    uint32_t old_rare_seed = 2403515380u;

    memset(&reserve, 0, sizeof(reserve));
    memset(&population, 0, sizeof(population));
    memset(&group, 0, sizeof(group));
    memset(animals, 0, sizeof(animals));

    population.name_hash_id = 0xD15DFA04u;
    population.groups.begin = &group;
    population.groups.end = (uint8_t *)&group + sizeof(group);
    population.groups.capacity = population.groups.end;

    group.animals.begin = animals;
    group.animals.end = (uint8_t *)animals + sizeof(animals);
    group.animals.capacity = group.animals.end;

    animals[0].gender = 1;
    animals[0].visual_variation_seed = 1u;
    animals[0].id = 101u;

    animals[1].gender = 2;
    animals[1].visual_variation_seed = old_rare_seed;
    animals[1].id = 102u;

    animals[2].gender = 1;
    animals[2].feature_modifiers = 1u; /* Great One flag */
    animals[2].visual_variation_seed = 1u;
    animals[2].id = 103u;

    animals[3].gender = 1;
    animals[3].is_scripted = 1u;
    animals[3].visual_variation_seed = 1u;
    animals[3].id = 104u;

    animals[4].gender = 1;
    animals[4].feature_modifiers = 3u; /* Unknown combined flags */
    animals[4].visual_variation_seed = 789u;
    animals[4].id = 105u;

    reserve.populations.begin = &population;
    reserve.populations.end = (uint8_t *)&population + sizeof(population);
    reserve.populations.capacity = reserve.populations.end;

    assert(cotw_population_apply_rare_fur(&reserve) == 1u);
    assert(animals[0].visual_variation_seed != 1u);
    assert(cotw_fur_draw(0xD15DFA04u, 1, animals[0].visual_variation_seed,
                         &variant, &weight, &total));
    assert((uint64_t)weight * 100u <= total);
    assert(animals[1].visual_variation_seed == old_rare_seed);
    assert(animals[2].visual_variation_seed == 1u);
    assert(animals[3].visual_variation_seed == 1u);
    assert(animals[4].visual_variation_seed == 789u);

    /* Experimental Great One bit: choose a male, and at most one per reserve. */
    animals[0].gender = 2u; /* Female must not be selected. */
    animals[1].gender = 1u; /* Male candidate. */
    for (size_t i = 0; i < 5; ++i)
        animals[i].feature_modifiers = 0u;
    animals[3].is_scripted = 1u;
    animals[4].feature_modifiers = 2u; /* Preserve unknown feature flags. */
    assert(cotw_population_mark_great_one_wolf_checked(&reserve, 0, 0) == 1u);
    assert(animals[0].feature_modifiers == 0u);
    assert((animals[1].feature_modifiers & 1u) != 0u);
    assert(animals[4].feature_modifiers == 2u);
    assert(cotw_population_mark_great_one_wolf_checked(&reserve, 0, 0) == 0u);

    for (size_t i = 0; i < 5; ++i) {
        animals[i].feature_modifiers = 0u;
        animals[i].gender = 2u;
    }
    assert(cotw_population_mark_great_one_wolf_checked(&reserve, 0, 0) == 0u);

    for (size_t i = 0; i < 5; ++i)
        animals[i].feature_modifiers = 0u;
    animals[1].gender = 1u;
    assert(cotw_population_mark_great_one_wolf_checked(
               &reserve, deny_writes, 0) == 0u);
    for (size_t i = 0; i < 5; ++i)
        assert(animals[i].feature_modifiers == 0u);

    population.name_hash_id = 0x12345678u;
    for (size_t i = 0; i < 5; ++i)
        animals[i].feature_modifiers = 0u;
    assert(cotw_population_mark_great_one_wolf_checked(&reserve, 0, 0) == 0u);

    reserve.populations.end = (void *)((uintptr_t)reserve.populations.begin - 1u);
    assert(cotw_population_apply_rare_fur(&reserve) == 0u);
    return 0;
}
