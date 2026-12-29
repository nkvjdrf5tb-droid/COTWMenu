#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "profile_data.h"

_Static_assert(COTW_ADF_PROFILE_LEVEL_OFFSET == 0x0Cu, "ADF level offset");
_Static_assert(COTW_ADF_PROFILE_XP_OFFSET == 0x10u, "ADF XP offset");
_Static_assert(COTW_ADF_PROFILE_SKILL_POINTS_OFFSET == 0x14u, "ADF skill points offset");
_Static_assert(COTW_ADF_PROFILE_PERK_POINTS_OFFSET == 0x18u, "ADF perk points offset");
_Static_assert(COTW_ADF_PROFILE_CASH_OFFSET == 0x9Cu, "ADF cash offset");
_Static_assert(COTW_ADF_PROFILE_WEAPON_LEVEL_SLOT == 0xA0u, "ADF weapon level slot");
_Static_assert(COTW_ADF_PROFILE_WEAPON_SCORE_SLOT == 0xB0u, "ADF weapon score slot");
_Static_assert(COTW_ADF_PROFILE_EQUIPMENT_SLOT == 0xC0u, "ADF equipment slot");

int main(void)
{
    uint8_t profile[0xA4];
    memset(profile, 0, sizeof(profile));

    cotw_profile_write_u32(profile, COTW_ADF_PROFILE_LEVEL_OFFSET, 60u);
    cotw_profile_write_u32(profile, COTW_ADF_PROFILE_PERK_POINTS_OFFSET, 7u);
    cotw_profile_write_u32(profile, COTW_ADF_PROFILE_CASH_OFFSET, 500000u);
    cotw_profile_write_u32(profile, COTW_ADF_PROFILE_SKILL_POINTS_OFFSET, 12u);
    cotw_profile_write_u32(profile, COTW_ADF_PROFILE_XP_OFFSET, 1200u);

    assert(cotw_profile_read_u32(profile, COTW_ADF_PROFILE_LEVEL_OFFSET) == 60u);
    assert(cotw_profile_read_u32(profile, COTW_ADF_PROFILE_PERK_POINTS_OFFSET) == 7u);
    assert(cotw_profile_read_u32(profile, COTW_ADF_PROFILE_CASH_OFFSET) == 500000u);
    assert(cotw_profile_read_u32(profile, COTW_ADF_PROFILE_SKILL_POINTS_OFFSET) == 12u);
    assert(cotw_profile_add_u32(profile, COTW_ADF_PROFILE_XP_OFFSET, 800u) == 2000u);
    assert(cotw_profile_raise_to_minimum(profile, COTW_ADF_PROFILE_CASH_OFFSET, 1000000u) == 1000000u);
    assert(cotw_profile_raise_to_minimum(profile, COTW_ADF_PROFILE_CASH_OFFSET, 500000u) == 1000000u);
    assert(cotw_profile_add_u32(profile, COTW_ADF_PROFILE_CASH_OFFSET, UINT32_MAX) == UINT32_MAX);
    assert(cotw_profile_read_u32(profile, COTW_ADF_PROFILE_CASH_OFFSET) == UINT32_MAX);
    assert(cotw_profile_add_u32(0, COTW_ADF_PROFILE_CASH_OFFSET, 1u) == 0u);
    return 0;
}
