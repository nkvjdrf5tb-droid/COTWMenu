#ifndef COTW_PROFILE_DATA_H
#define COTW_PROFILE_DATA_H

#include <stdint.h>

/*
 * ADF v4 serialized PlayerProfileData_22 offsets only.
 * These are NOT runtime C++ object offsets or live process addresses.
 * This module exists for offline format tests and is not linked into the PRX.
 */
#define COTW_ADF_PROFILE_LEVEL_OFFSET       0x0Cu
#define COTW_ADF_PROFILE_XP_OFFSET          0x10u
#define COTW_ADF_PROFILE_SKILL_POINTS_OFFSET 0x14u
#define COTW_ADF_PROFILE_PERK_POINTS_OFFSET 0x18u
#define COTW_ADF_PROFILE_CASH_OFFSET        0x9Cu
#define COTW_ADF_PROFILE_WEAPON_LEVEL_SLOT  0xA0u
#define COTW_ADF_PROFILE_WEAPON_SCORE_SLOT  0xB0u
#define COTW_ADF_PROFILE_EQUIPMENT_SLOT     0xC0u

uint32_t cotw_profile_read_u32(const void *profile, uint32_t offset);
void cotw_profile_write_u32(void *profile, uint32_t offset, uint32_t value);
uint32_t cotw_profile_add_u32(void *profile, uint32_t offset, uint32_t amount);
uint32_t cotw_profile_raise_to_minimum(void *profile, uint32_t offset, uint32_t target);

#endif
