#ifndef COTW_POPULATION_DATA_H
#define COTW_POPULATION_DATA_H

#include <stddef.h>
#include <stdint.h>

typedef struct cotw_game_vector {
    void *allocator;
    void *begin;
    void *end;
    void *capacity;
} cotw_game_vector;

typedef struct cotw_animal_runtime {
    uint8_t gender;
    uint8_t reserved_01[3];
    float weight;
    float score;
    uint8_t feature_modifiers;
    uint8_t is_scripted;
    uint8_t reserved_0e[2];
    uint32_t visual_variation_seed;
    uint32_t id;
    float map_x;
    float map_y;
} cotw_animal_runtime;

typedef struct cotw_animal_group_runtime {
    uint32_t spawn_area_id;
    uint32_t reserved_04;
    cotw_game_vector need_zone_path_guids;
    cotw_game_vector animals;
    uint32_t id;
    uint32_t reserved_4c;
} cotw_animal_group_runtime;

typedef struct cotw_animal_population_runtime {
    uint32_t name_hash_id;
    uint32_t reserved_04;
    cotw_game_vector groups;
    cotw_game_vector repopulate_data;
    float initial_total_score;
    uint32_t initial_num_animals;
    uint32_t revision;
    cotw_game_vector group_to_warren_id;
    uint16_t replenishment_skip_counter;
    uint8_t reserved_7a[6];
    cotw_game_vector conditions_fulfilled;
} cotw_animal_population_runtime;

typedef struct cotw_population_reserve_runtime {
    uint8_t already_converted;
    uint8_t reserved_01[7];
    cotw_game_vector populations;
    cotw_game_vector hunting_pressure_map;
    uint32_t reserve_seed;
    uint16_t atypicals_cooldown_time;
    uint8_t reserved_4e[2];
} cotw_population_reserve_runtime;

/* Runtime reserve/population/group/animal layouts confirmed from CUSA08661
 * v02.11 type-specific copy routines. Use only with reserve-copy objects. */
typedef int (*cotw_population_memory_check_fn)(const void *address, size_t bytes,
                                               int writable, void *userdata);
#define COTW_GREY_WOLF_SPECIES_HASH 0xD15DFA04u

size_t cotw_population_mark_great_one_wolf_checked(
    cotw_population_reserve_runtime *reserve,
    cotw_population_memory_check_fn memory_check, void *userdata);
size_t cotw_population_apply_rare_fur(cotw_population_reserve_runtime *reserve);
size_t cotw_population_apply_rare_fur_checked(
    cotw_population_reserve_runtime *reserve,
    cotw_population_memory_check_fn memory_check, void *userdata);

#endif
