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

The v02.11 profile-copy target is at RVA `0x0011900A0`, called from the
`PlayerProfileData_22` dispatch path at RVA `0x00109DA7F`. The hook verifies the
exact callsite bytes and function prologue before installing a trampoline.
After the original copy completes, it checks that the destination prefix is
read/write and applies only user-enabled minimum targets:

- Money at `+0x0C` raised to 1,000,000.
- Experience at `+0xA0` raised to 1,000,000.
- Skill points at `+0x18` raised to 99.

The updates are idempotent (they never lower a higher existing value), default
off, and applied only to the copied profile object. Perk points, level, and the
separate `m_Cash` property remain unresolved and are not modified. If the
CUSA08661/02.11 checks fail, the profile hook remains inactive and the player
menu reports it as not ready. The hook is compiled into the PRX but still needs
PS4 hardware validation. These are member offsets inside the checked copy
object, not standalone process addresses.
