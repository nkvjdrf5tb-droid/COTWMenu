#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "profile_data.h"

int main(void)
{
    uint8_t profile[0xA4];
    memset(profile, 0, sizeof(profile));

    cotw_profile_write_u32(profile, COTW_PROFILE_LEVEL_OFFSET, 60u);
    cotw_profile_write_u32(profile, COTW_PROFILE_XP_OFFSET, 1200u);
    cotw_profile_write_u32(profile, COTW_PROFILE_CASH_OFFSET, 500000u);

    assert(cotw_profile_read_u32(profile, COTW_PROFILE_LEVEL_OFFSET) == 60u);
    assert(cotw_profile_add_u32(profile, COTW_PROFILE_XP_OFFSET, 800u) == 2000u);
    assert(cotw_profile_add_u32(profile, COTW_PROFILE_CASH_OFFSET, 1000000u) == 1500000u);
    assert(cotw_profile_add_u32(profile, COTW_PROFILE_CASH_OFFSET, UINT32_MAX) == UINT32_MAX);
    assert(cotw_profile_read_u32(profile, COTW_PROFILE_CASH_OFFSET) == UINT32_MAX);
    assert(cotw_profile_add_u32(0, COTW_PROFILE_CASH_OFFSET, 1u) == 0u);
    return 0;
}
