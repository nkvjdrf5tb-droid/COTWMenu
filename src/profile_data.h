#ifndef COTW_PROFILE_DATA_H
#define COTW_PROFILE_DATA_H

#include <stdint.h>

#define COTW_PROFILE_LEVEL_OFFSET       0x0Cu
#define COTW_PROFILE_XP_OFFSET          0x10u
#define COTW_PROFILE_SKILL_POINTS_OFFSET 0x14u
#define COTW_PROFILE_PERK_POINTS_OFFSET 0x18u
#define COTW_PROFILE_CASH_OFFSET        0xA0u

/* Pure helpers for the v02.11 deserialized PlayerProfileData_22 layout.
 * Do not call on a live pointer until its lifetime and ownership are verified.
 */
uint32_t cotw_profile_read_u32(const void *profile, uint32_t offset);
void cotw_profile_write_u32(void *profile, uint32_t offset, uint32_t value);
uint32_t cotw_profile_add_u32(void *profile, uint32_t offset, uint32_t amount);

#endif
