#ifndef COTW_PROFILE_DATA_H
#define COTW_PROFILE_DATA_H

#include <stddef.h>
#include <stdint.h>

/* Verified against the PlayerProfileData_22 ADF v4 root (type hash
 * 0x94210B1F, size 0x1A5E0) and its matching v02.11 EBOOT dispatch case. */
#define COTW_PROFILE_LEVEL_OFFSET           0x0Cu
#define COTW_PROFILE_EXPERIENCE_OFFSET      0x10u
#define COTW_PROFILE_SKILL_POINTS_OFFSET     0x14u
#define COTW_PROFILE_PERK_POINTS_OFFSET      0x18u
#define COTW_PROFILE_MONEY_OFFSET            0x9Cu
#define COTW_PROFILE_WEAPON_LEVEL_OFFSET     0xA0u
#define COTW_PROFILE_WEAPON_SCORE_OFFSET     0xB0u
#define COTW_PROFILE_EQUIPMENT_UNLOCKED_OFFSET 0xC0u
#define COTW_PROFILE_EQUIPMENT_UNLOCKED_COUNT  1024u
#define COTW_PROFILE_EQUIPMENT_UNLOCKED_BYTES \
    (COTW_PROFILE_EQUIPMENT_UNLOCKED_COUNT * sizeof(uint32_t))
#define COTW_PROFILE_MIN_BYTES \
    (COTW_PROFILE_EQUIPMENT_UNLOCKED_OFFSET + COTW_PROFILE_EQUIPMENT_UNLOCKED_BYTES)

#define COTW_PROFILE_MONEY_TARGET            1000000u
#define COTW_PROFILE_EXPERIENCE_TARGET       1000000u
#define COTW_PROFILE_SKILL_POINTS_TARGET     99u

/* Pure host-test helpers only; not linked into the installable SPRX. */
uint32_t cotw_profile_read_u32(const void *profile, uint32_t offset);
void cotw_profile_write_u32(void *profile, uint32_t offset, uint32_t value);
uint32_t cotw_profile_add_u32(void *profile, uint32_t offset, uint32_t amount);
uint32_t cotw_profile_raise_to_minimum(void *profile, uint32_t offset, uint32_t target);
int cotw_profile_unlock_all_weapons(void *profile, size_t profile_size);

#endif
