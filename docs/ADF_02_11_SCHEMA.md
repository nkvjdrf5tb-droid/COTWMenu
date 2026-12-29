# CUSA08661 v02.11 serialized save schema

This note records ADF v4 structures observed in the version-matched Apollo exports
and the supplied EBOOT. These are **serialized ADF field offsets**, not verified
runtime object offsets. Do not use them as live-memory addresses.

## Population records

Root type: `AnimalPopulationReserveData_9`.

- `AlreadyConverted`: UInt8 at +0.
- `Populations`: array slot at +8.
- `HuntingPressureMap`: array slot at +24.
- `ReserveSeed`: UInt32 at +40.
- `AtypicalsCooldownTime`: UInt16 at +44.

`AnimalPopulationData_8` (96 bytes) includes `NameHashId`, `Groups`,
`RepopulateData`, `InitialTotalScore`, `InitialNumAnimals`, `Revision`,
`GroupToWarrenId`, `RepopulationSkipCounter`, and `ConditionsFulfilled`.

`AnimalGroupData_5` (48 bytes) includes `SpawnAreadId`,
`NeedZonePathGuids`, `Animals`, and `Id`.

`AnimalData_5` (32 bytes) fields:

| Field | Type | Offset |
|---|---|---:|
| Gender | UInt8 | 0 |
| Weight | Float32 | 4 |
| Score | Float32 | 8 |
| FeatureModifiers | structure | 12 |
| IsScripted | UInt8 | 13 |
| VisualVariationSeed | UInt32 | 16 |
| Id | UInt32 | 20 |
| MapPosition | Vector2 | 24 |

The ADF array/pointer field occupies a 16-byte slot:
`relative offset, capacity, count, reserved`. The third word is the element
count; capacity must never be treated as the count.

## Player profile

Root type observed: `PlayerProfileData_22`.

| Field | Type | Serialized offset |
|---|---|---:|
| Level | UInt32 | 12 |
| Xp | UInt32 | 16 |
| SkillPoints | UInt32 | 20 |
| PerkPoints | UInt32 | 24 |
| Cash | UInt32 | 156 |
| WeaponLevel | array slot | 160 |
| WeaponScore | array slot | 176 |
| EquipmentUnlocked | array slot | 192 |

These values and offsets describe the ADF serialization only. The runtime player
profile may use a different allocation/layout and must be located independently.

## Important limitations

- `AnimalData_5` has no explicit `IsGreatOne` field in this schema.
- `FeatureModifiers.Flags` was zero in the inspected population records; it is not
  yet a verified Great One switch.
- `MapPosition` is present in the schema but is zero in the inspected population
  records, so it cannot be used as a live animal position.
- `VisualVariationSeed` is a saved per-animal seed. Do not assume changing it in
  a serialized file changes an already-instantiated live animal.
- Do not implement Great One, rare-fur, player, or weapon writes from these ADF
  offsets alone. A runtime binding and a safe update point must be verified against
  CUSA08661 v02.11 first.

## Reference

The ADF v4 grammar and save-container layout were independently documented in the
MIT-licensed `hakkitoudouble/waypoint` project. Its parser and data tables are not
bundled here; this note records only the structure needed for version-specific
reverse-engineering.


## Runtime layout recovered from the v02.11 EBOOT

The EBOOT's ADF type-hash dispatcher compares reserve root hash
`0x480C5171` and calls the reserve deserializer at RVA `0x00118F790`.
The callsite is RVA `0x001099C14`. The implementation verifies both byte
signatures and the exact title/version before installing its detour.

The deserializer output uses a 32-byte game vector:
`allocator, begin, end, capacity`. The element pointer is at vector offset +8.

Runtime structures recovered from the deserializer:

- Reserve root: populations vector at +0x08, hunting-pressure vector at +0x28,
  reserve seed at +0x48, atypicals cooldown at +0x4C.
- Population record: 0xA0-byte stride; species hash at +0x00, groups vector at
  +0x08, repopulate-data vector at +0x28, initial score at +0x48, initial count
  at +0x4C, revision at +0x50, group-to-warren vector at +0x58, replenishment
  skip counter at +0x78, conditions vector at +0x80.
- Group record: 0x50-byte stride; need-zone vector at +0x08, animal vector at
  +0x28, group ID at +0x48.
- Animal record: 0x20-byte stride. The deserializer copies its fields into the
  runtime record with the same offsets as the serialized record; the seed remains
  at +0x10.

The rare-fur load hook uses these runtime layouts only after the version-specific
callsite and function prologue match. It changes only `VisualVariationSeed` for
non-scripted, non-feature-modified animals whose current fur is not already rare.
It leaves population counts, species hashes, weights, scores, IDs, and Great One
state untouched.

This is static EBOOT analysis and a code implementation, not PS4 hardware
validation. The hook must still be validated in-game before claiming that the
game consumes the modified seed for its spawned animal appearance.
