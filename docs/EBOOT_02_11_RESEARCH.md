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
