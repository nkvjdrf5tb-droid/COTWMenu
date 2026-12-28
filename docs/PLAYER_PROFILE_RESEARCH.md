# Player profile v02.11 research

The supplied EBOOT contains the `PlayerProfileData_22` type name and a
type-hash dispatch branch that invokes a type-specific copy routine at RVA
`0x0011900A0`. The routine copies a 0xC0-byte prefix, then additional 0x1000-byte
and 0x200-byte blocks plus dynamic vectors; the full object is substantially
larger than 0xC0. The copy itself does not prove destination ownership or
lifetime.

Additional EBOOT UI/property code references several member-name strings and
reads values from candidate profile-related objects:

| Member name | Observed read offset | Confidence |
|---|---:|---|
| `m_Money` | `+0x0C` | Direct property-read sequence |
| `m_Experience` | `+0xA0` | Direct property-read sequence |
| `m_SkillPoints` | `+0x18` | Direct property-read sequence |
| `m_PerkPoints` | unresolved | Property name found; backing object/offset not isolated |
| `m_Level` | unresolved | Property name found; backing object/offset not isolated |
| `m_Cash` | unresolved | Separate property name; backing object/offset not isolated |

The previous candidate helper offsets in `src/profile_data.c` do not agree
with these EBOOT property reads (notably XP and money were reversed), so they
must not be treated as verified. The helper remains host-test-only and is
excluded from the installable SPRX. No profile pointer is captured and no
money, XP, skill, perk, or level writes are enabled.

Next research step: identify the exact `PlayerProfileData_22` type descriptor
and correlate each property accessor with the copy routine's destination
object before defining a live layout or hook. Do not use these offsets as
standalone process addresses.
