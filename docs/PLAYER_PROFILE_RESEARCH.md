# Player profile v02.11 research

The supplied v02.11 EBOOT's ADF type-hash dispatcher compares
`PlayerProfileData_22` hash `0x94210B1F` and calls the profile deserializer
at RVA `0x0011900A0`. The type-specific branch is at RVA `0x00109DA7F`.
The deserializer copies the following scalar fields into its output object:

| Field | Runtime output offset |
|---|---:|
| Level | +0x0C |
| Xp | +0x10 |
| SkillPoints | +0x14 |
| PerkPoints | +0x18 |
| Cash | +0xA0 |

These offsets are established by the v02.11 EBOOT deserializer's explicit
loads/stores. `src/profile_data.c` contains pure, host-tested read/write helpers
for those offsets.

The deserializer output pointer is not yet proven to be the long-lived player
profile object used by gameplay. No profile pointer is captured, and the helpers
are not wired to menu actions or the live plugin. Do not use these offsets as
standalone process addresses. A version-guarded hook and hardware validation are
still required before enabling money, XP, skill, or perk writes.
