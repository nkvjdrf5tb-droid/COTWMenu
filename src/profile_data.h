#ifndef COTW_PROFILE_DATA_H
#define COTW_PROFILE_DATA_H

#include <stdint.h>

/* Candidate member offsets observed in v02.11 property-read code.
 * They are not a verified standalone object layout or live process address. */
#define COTW_PROFILE_MONEY_OFFSET          0x0Cu
#define COTW_PROFILE_SKILL_POINTS_OFFSET    0x18u
#define COTW_PROFILE_EXPERIENCE_OFFSET      0xA0u

/* Pure host-test helpers only; not linked into the installable SPRX. */
uint32_t cotw_profile_read_u32(const void *profile, uint32_t offset);
void cotw_profile_write_u32(void *profile, uint32_t offset, uint32_t value);
uint32_t cotw_profile_add_u32(void *profile, uint32_t offset, uint32_t amount);

#endif
