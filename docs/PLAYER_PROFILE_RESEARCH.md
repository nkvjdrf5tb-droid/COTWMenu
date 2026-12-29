# Player profile v02.11 research

## Confirmed serialized schema

The saved ADF v4 exports identify the root as `PlayerProfileData_22`.
The root type hash observed in the v02.11 EBOOT dispatch is `0x94210B1F`.
The ADF schema records these serialized offsets:

| Field | ADF serialized offset |
|---|---:|
| Level | `0x0C` |
| XP | `0x10` |
| SkillPoints | `0x14` |
| PerkPoints | `0x18` |
| Cash | `0x9C` |
| WeaponLevel array slot | `0xA0` |
| WeaponScore array slot | `0xB0` |
| EquipmentUnlocked array slot | `0xC0` |

These offsets describe the serialized ADF byte stream only. They are not
runtime C++ object offsets, live addresses, or proof of the element types,
capacity, or contents of the runtime vectors.

## Runtime EBOOT observations

The v02.11 EBOOT contains the `PlayerProfileData_22` type name and a
type-hash dispatch branch that invokes a type-specific copy routine at RVA
`0x0011900A0`. The routine copies a 0xC0-byte prefix, then additional
0x1000-byte and 0x200-byte blocks plus dynamic vectors. The full object is
substantially larger than 0xC0. The copy itself does not prove destination
ownership, object lifetime, or that the serialized layout matches the runtime
object.

Separate EBOOT UI/property code references member-name strings and reads values
from candidate profile-related objects:

| Member name | Observed read offset | Confidence |
|---|---:|---|
| `m_Money` | `+0x0C` | Direct property-read sequence; root object not proven |
| `m_Experience` | `+0xA0` | Direct property-read sequence; root object not proven |
| `m_SkillPoints` | `+0x18` | Direct property-read sequence; root object not proven |
| `m_PerkPoints` | unresolved | Property name found; backing object/offset not isolated |
| `m_Level` | unresolved | Property name found; backing object/offset not isolated |
| `m_Cash` | unresolved | Separate property name; backing object/offset not isolated |

These property-read offsets must not be conflated with the ADF offsets above.
The candidate runtime object and its relationship to the deserialized
`PlayerProfileData_22` root have not been established.

## Current implementation status

No player-profile runtime hook is enabled or linked into the installable PRX.
The earlier experimental hook was removed from the build because it treated
serialized ADF offsets as runtime object offsets. That was not sufficiently
verified and could have corrupted player data.

The remaining `profile_data.c` helpers are offline-only scalar test helpers.
They are not linked into the PRX and do not read or write the live game profile.
The menu therefore reports player boosts and weapon unlocks as unavailable.

## Required work before enabling player actions

1. Trace the v02.11 copy routine's full destination layout, including dynamic
   vector ownership, lengths, and element types.
2. Establish the lifetime of the destination object after the copy returns.
3. Correlate runtime members with the ADF schema without assuming offsets match.
4. Verify the exact runtime `EquipmentUnlocked` vector representation and
   authoritative weapon IDs before any unlock write.
5. Add bounds-checked host fixtures and signature/version checks, then validate
   on the target PS4 with a backed-up save.

Do not implement player boosts or weapon unlocks from ADF serialized offsets
alone. Never reuse offsets from older game versions.
