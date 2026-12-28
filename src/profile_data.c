#include "profile_data.h"

#include <string.h>

#include "weapon_hashes.h"

_Static_assert(COTW_WEAPON_HASH_COUNT <= COTW_PROFILE_EQUIPMENT_UNLOCKED_COUNT,
               "weapon catalog must fit in the EquipmentUnlocked array");

uint32_t cotw_profile_read_u32(const void *profile, uint32_t offset)
{
    uint32_t value = 0;
    if (profile) memcpy(&value, (const uint8_t *)profile + offset, sizeof(value));
    return value;
}

void cotw_profile_write_u32(void *profile, uint32_t offset, uint32_t value)
{
    if (profile) memcpy((uint8_t *)profile + offset, &value, sizeof(value));
}

uint32_t cotw_profile_add_u32(void *profile, uint32_t offset, uint32_t amount)
{
    uint32_t current, next;
    if (!profile) return 0;
    current = cotw_profile_read_u32(profile, offset);
    next = UINT32_MAX - current < amount ? UINT32_MAX : current + amount;
    cotw_profile_write_u32(profile, offset, next);
    return next;
}

uint32_t cotw_profile_raise_to_minimum(void *profile, uint32_t offset,
                                       uint32_t target)
{
    uint32_t current = cotw_profile_read_u32(profile, offset);
    if (current < target) {
        cotw_profile_write_u32(profile, offset, target);
        return target;
    }
    return current;
}

static uint32_t read_unlocked_hash(const uint8_t *profile, size_t index)
{
    uint32_t value = 0;
    size_t offset = COTW_PROFILE_EQUIPMENT_UNLOCKED_OFFSET +
                    index * sizeof(value);
    memcpy(&value, profile + offset, sizeof(value));
    return value;
}

static void write_unlocked_hash(uint8_t *profile, size_t index, uint32_t value)
{
    size_t offset = COTW_PROFILE_EQUIPMENT_UNLOCKED_OFFSET +
                    index * sizeof(value);
    memcpy(profile + offset, &value, sizeof(value));
}

int cotw_profile_unlock_all_weapons(void *profile, size_t profile_size)
{
    uint8_t *bytes = (uint8_t *)profile;
    size_t used = 0;
    size_t missing = 0;
    size_t added = 0;

    if (!profile || profile_size < COTW_PROFILE_MIN_BYTES)
        return -1;

    for (size_t i = 0; i < COTW_PROFILE_EQUIPMENT_UNLOCKED_COUNT; ++i) {
        if (read_unlocked_hash(bytes, i) != 0u)
            used = i + 1u;
    }

    /* Preflight capacity before changing anything. */
    for (size_t weapon = 0; weapon < COTW_WEAPON_HASH_COUNT; ++weapon) {
        uint32_t hash = cotw_weapon_hashes[weapon];
        int duplicate = 0;
        int found = 0;

        for (size_t prior = 0; prior < weapon; ++prior) {
            if (cotw_weapon_hashes[prior] == hash) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate)
            continue;

        for (size_t slot = 0; slot < used; ++slot) {
            if (read_unlocked_hash(bytes, slot) == hash) {
                found = 1;
                break;
            }
        }
        if (!found)
            ++missing;
    }

    if (missing > COTW_PROFILE_EQUIPMENT_UNLOCKED_COUNT - used)
        return -1;

    for (size_t weapon = 0; weapon < COTW_WEAPON_HASH_COUNT; ++weapon) {
        uint32_t hash = cotw_weapon_hashes[weapon];
        int duplicate = 0;
        int found = 0;

        for (size_t prior = 0; prior < weapon; ++prior) {
            if (cotw_weapon_hashes[prior] == hash) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate)
            continue;

        for (size_t slot = 0; slot < used; ++slot) {
            if (read_unlocked_hash(bytes, slot) == hash) {
                found = 1;
                break;
            }
        }
        if (!found) {
            write_unlocked_hash(bytes, used++, hash);
            ++added;
        }
    }

    return (int)added;
}
