#include "profile_data.h"

#include <string.h>

/* Offline scalar helpers for host tests; never called from the live plugin. */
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
    uint32_t current;
    if (!profile) return 0;
    current = cotw_profile_read_u32(profile, offset);
    if (current < target) {
        cotw_profile_write_u32(profile, offset, target);
        return target;
    }
    return current;
}
