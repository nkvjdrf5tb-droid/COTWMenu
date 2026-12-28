# CUSA08661 v02.11 EBOOT research

Input: version-matched `eboot(3).bin`, SHA-256
`9458bfd028032daad7939c024908321e7120359cf9231a0fea2c5a476c997eb2`.

These are static string/reflection observations only. They are not verified runtime
addresses or writable offsets.

## Animal population save types

The executable contains RTTI/type-name strings for:

- `SAnimalPopulationManagerSaveData`
- `SAnimalPopulationReserveSaveData`
- `SAnimalPopulationSaveData`
- `SAnimalGroupSaveData`
- `SAnimalSaveData`
- `SRepopulateSaveData`
- `SNeedZonePathSaveData`

The save reflection-name table includes:

- `AnimalData_1`: `Weight`, `VisualVariationSeed`, `MapPosition`.
- `AnimalGroupData_1`: `SpawnAreadId`, `NeedZonePathGuids`, `Animals`.
- `AnimalPopulationData_1`: `NameHashId`, `Groups`, `RepopulateData`,
  `InitialTotalScore`, `InitialNumAnimals`, `Revision`.
- `AnimalPopulationReserveData_1`: `Populations`, `HuntingPressureMap`.
- A later animal reflection type includes `IsGreatOne`.

The binary contains the population file patterns `animal_population_%d` and
`animal_snapshot_%d`, and a diagnostic for animal IDs outside the valid range.

## Gameplay tuning strings

Candidate tuning/reflection names include `animal_type_name_hash`,
`animal_scores`, `type_rarity`, `is_great_one_specific`,
`fur_length_deviation`, `model_variation_name_male`,
`model_variation_name_female`, `trophy_variation_index`, and
`use_great_one_specific_variations_only`.

These strings establish schema concepts only. They do not prove a safe runtime edit
path, identify a specific animal's live object, or establish how
`VisualVariationSeed` maps to a fur variant.

## Next requirements

1. Decode representative v02.11 `animal_population_*.adf` exports and correlate
   serialized fields with the reflection names.
2. Confirm serializer/type version, field widths, ordering, vector layout, and
   checksums before any save-file mutation.
3. Trace v02.11 consumers of `VisualVariationSeed` and determine whether rare fur
   and Great One state are selected from this seed or separate data.
4. Establish runtime addresses and object lifetimes from v02.11 before implementing
   live menu actions.

Do not reuse offsets from older game versions. These observations alone do not
authorize game-memory writes or save-file rewrites.

## Exported population ADF validation

The 23 user-exported population files were inspected read-only. Each begins with a
5-byte serialization prefix followed by an uncompressed ADF image (magic
` FDA`); this is not the zlib-wrapped `SAVE/COMP` container used by other save
files. The ADF root in populated reserves is
`AnimalPopulationReserveData_9`. Its fields include `Populations`,
`ReserveSeed`, and `AtypicalsCooldownTime`.

The decoded nested schema is:
- `AnimalPopulationData_8`: `NameHashId`, `Groups`, `InitialTotalScore`,
  `InitialNumAnimals`, `Revision`, and related repopulation fields.
- `AnimalGroupData_5`: `SpawnAreadId`, `NeedZonePathGuids`, `Animals`,
  and `Id`.
- `AnimalData_5` (32 bytes): `Gender` at +0, `Weight` at +4,
  `Score` at +8, `FeatureModifiers` at +12, `IsScripted` at +13,
  `VisualVariationSeed` at +16, `Id` at +20, and `MapPosition` at +24.
  `VisualVariationSeed` is a 32-bit unsigned value.

Populated exports decoded successfully for indices 0, 1, 3, 6, 12, 18, and 19;
the remaining exported files contain zero population entries. The populated
files contain 22,960 serialized animal records in total. This confirms the
save-field layout and provides real reserve data for future analysis; it does
not establish the seed-to-fur mapping or prove that changing a seed alone
produces a selected fur. The current `AnimalData_5` schema has no explicit
`IsGreatOne` field, so Great One state must not be inferred from that flag
being absent or from a visual seed guess.
