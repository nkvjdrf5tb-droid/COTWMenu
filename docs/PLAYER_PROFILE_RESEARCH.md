# Player profile v02.11 research

The supplied EBOOT contains the type-name string `PlayerProfileData_22` and
a type-hash dispatch branch at RVA `0x00109DA7F` that calls a type-specific
copy routine at RVA `0x0011900A0`. The routine copies a 0xC0-byte region from
one object to another; this is static disassembly evidence for a copy path, not
proof of a deserialization event or of a long-lived gameplay object.

The current candidate scalar offsets are:

| Field | Candidate offset |
|---|---:|
| Level | +0x0C |
| Xp | +0x10 |
| SkillPoints | +0x14 |
| PerkPoints | +0x18 |
| Cash | +0xA0 |

These offsets are mirrored by pure read/write helpers in `src/profile_data.c`
and host-tested on synthetic buffers only. The copy routine itself does not
identify these names or establish that these offsets are the final live profile
layout. They remain hypotheses pending correlation with the full v02.11 ADF
schema and runtime ownership.

No profile pointer is captured, and the helpers are not wired to menu actions
or the live plugin. Do not use these offsets as standalone process addresses.
A version-guarded hook, field-layout confirmation, and hardware validation are
required before enabling money, XP, skill, or perk writes.


## Equipment and weapon arrays in the ADF schema

The profile schema also contains these fixed-size UInt32 arrays:

- `WeaponLevel`: 4 entries.
- `WeaponScore`: 4 entries.
- `EquipmentUnlocked`, `EquipmentOwned`, `EquipmentAmount`, and
  `EquipmentBackPack`: 1024 entries each.
- `Skills` and `SkillLevel`: 128 entries each.

The presence and sizes of these arrays are confirmed in the profile ADF
definitions. The meaning of each equipment index/hash and the exact runtime
array offsets have not been mapped. Therefore the menu's weapon, ammunition,
and equipment unlock actions remain disabled; writing blanket values into these
arrays would be unsafe.
