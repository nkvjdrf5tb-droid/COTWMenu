#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "profile_data.h"

_Static_assert(COTW_PROFILE_LEVEL_OFFSET == 0x0Cu, "level offset");
_Static_assert(COTW_PROFILE_EXPERIENCE_OFFSET == 0x10u, "XP offset");
_Static_assert(COTW_PROFILE_SKILL_POINTS_OFFSET == 0x14u, "skill points offset");
_Static_assert(COTW_PROFILE_PERK_POINTS_OFFSET == 0x18u, "perk points offset");
_Static_assert(COTW_PROFILE_MONEY_OFFSET == 0x9Cu, "cash offset");
_Static_assert(COTW_PROFILE_WEAPON_LEVEL_OFFSET == 0xA0u, "weapon level offset");
_Static_assert(COTW_PROFILE_WEAPON_SCORE_OFFSET == 0xB0u, "weapon score offset");

int main(void)
{
    uint8_t profile[COTW_PROFILE_MIN_BYTES];
    memset(profile, 0, sizeof(profile));

    cotw_profile_write_u32(profile, COTW_PROFILE_LEVEL_OFFSET, 60u);
    cotw_profile_write_u32(profile, COTW_PROFILE_PERK_POINTS_OFFSET, 7u);
    cotw_profile_write_u32(profile, COTW_PROFILE_MONEY_OFFSET, 500000u);
    cotw_profile_write_u32(profile, COTW_PROFILE_SKILL_POINTS_OFFSET, 12u);
    cotw_profile_write_u32(profile, COTW_PROFILE_EXPERIENCE_OFFSET, 1200u);

    assert(cotw_profile_read_u32(profile, COTW_PROFILE_LEVEL_OFFSET) == 60u);
    assert(cotw_profile_read_u32(profile, COTW_PROFILE_PERK_POINTS_OFFSET) == 7u);
    assert(cotw_profile_read_u32(profile, COTW_PROFILE_MONEY_OFFSET) == 500000u);
    assert(cotw_profile_read_u32(profile, COTW_PROFILE_SKILL_POINTS_OFFSET) == 12u);
    assert(cotw_profile_add_u32(profile, COTW_PROFILE_EXPERIENCE_OFFSET, 800u) == 2000u);
    assert(cotw_profile_raise_to_minimum(profile, COTW_PROFILE_MONEY_OFFSET, 1000000u) == 1000000u);
    assert(cotw_profile_raise_to_minimum(profile, COTW_PROFILE_MONEY_OFFSET, 500000u) == 1000000u);
    assert(cotw_profile_add_u32(profile, COTW_PROFILE_MONEY_OFFSET, UINT32_MAX) == UINT32_MAX);
    assert(cotw_profile_read_u32(profile, COTW_PROFILE_MONEY_OFFSET) == UINT32_MAX);
    assert(cotw_profile_add_u32(0, COTW_PROFILE_MONEY_OFFSET, 1u) == 0u);
    return 0;
}
