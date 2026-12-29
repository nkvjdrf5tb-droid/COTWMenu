# CUSA08661 v02.11 EBOOT research

Input: version-matched `eboot(3).bin`, SHA-256
`9458bfd028032daad7939c024908321e7120359cf9231a0fea2c5a476c997eb2`.

The notes below distinguish static string/reflection observations from offsets and
layouts confirmed by disassembly of this exact binary. Static analysis does not
replace hardware validation of the live hook.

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
files contain 26,960 serialized animal records in total. This confirms the
save-field layout and provides real reserve data for future analysis; it does
not establish the seed-to-fur mapping or prove that changing a seed alone
produces a selected fur. The current `AnimalData_5` schema has no explicit
`IsGreatOne` field, so Great One state must not be inferred from that flag
being absent or from a visual seed guess.

## Retail import slots verified from the supplied 02.11 EBOOT

The supplied EBOOT was parsed as a retail `ET_SCE_EXEC_ASLR` ELF. Its SHA-256
is `9458bfd028032daad7939c024908321e7120359cf9231a0fea2c5a476c997eb2`.
The SCE dynamic string/symbol/jump-relocation tables identify these imports:

| Function | NID | Symbol index | `R_X86_64_JUMP_SLOT` `r_offset` (image-relative RVA) |
|---|---|---:|---:|
| `scePadReadState` | `YndgXqQVV7c` | 329 | `0x2b35368` |
| `sceVideoOutRegisterBuffers` | `w3BY+tAEiQY` | 375 | `0x2b35f60` |
| `sceGnmSubmitAndFlipCommandBuffers` | `xbxNatawohc` | 109 | `0x2b36738` |

All three relocations are type 7 (JUMP_SLOT). In an ELF dynamic relocation,
`r_offset` is already the image-relative virtual address of the relocation
target; it is not a file offset. Each value falls inside the PT_SCE_RELRO
virtual-address range, confirming that these are the runtime GOT RVAs:

- Pad read: `0x2b35368`
- VideoOut buffer registration: `0x2b35f60`
- GNM submit/flip: `0x2b36738`

For locating the corresponding bytes in the on-disk EBOOT only, translate
through PT_SCE_RELRO using
`file_offset = p_offset + (r_offset - p_vaddr)`. That file-offset conversion
must not be applied to the runtime hook address. The plugin adds each
`r_offset` directly to `sys_sdk_proc_info`'s image base. A mismatch against
the resolved system export fails closed; the RVAs are not generalized to
other game versions or EBOOT hashes.


**Analyzed EBOOT SHA-256:** `9458bfd028032daad7939c024908321e7120359cf9231a0fea2c5a476c997eb2` (the user-supplied CUSA08661 02.11 binary).

## Reserve deserializer and live structure layouts confirmed by disassembly

The exact 02.11 binary contains a reserve-data dispatch at RVA `0x1099C14`.
It compares the type hash `0x480C5171`, then calls the reserve deserializer at
RVA `0x118F790`. The callsite's 25 bytes and the callee's 14-byte prologue are
checked byte-for-byte before the plugin installs its hook.

The reserve deserializer has signature equivalent to
`int32_t DeserializeReserve(ExpandedReserveSaveData *out, const CompactSaveReserveData *in)`.
It expands the serialized population array (source stride `0x60`) into
expanded save-data objects with C++ vectors (destination stride `0xA0`), calling
`0x118F650` for each population. That function expands group objects from
source stride `0x30` to runtime stride `0x50`, calling `0x1177390`.
The group deserializer copies each 32-byte animal record into the runtime
animal vector.

The resulting deserializer-output layouts are therefore:

| Runtime object | Size | Confirmed fields |
|---|---:|---|
| Reserve | `0x50` | populations vector +`0x08`; hunting-pressure vector +`0x28`; reserve seed +`0x48`; atypical cooldown +`0x4C` |
| Population | `0xA0` | name hash +`0x00`; groups vector +`0x08`; repopulate vector +`0x28`; initial score +`0x48`; group-to-warren vector +`0x58`; conditions vector +`0x80` |
| Group | `0x50` | spawn area +`0x00`; need-zone vector +`0x08`; animals vector +`0x28`; group ID +`0x48` |
| Animal | `0x20` | gender +`0x00`; weight +`0x04`; score +`0x08`; feature modifiers +`0x0C`; scripted +`0x0D`; visual seed +`0x10`; ID +`0x14`; map position +`0x18` |

The game vector is 32 bytes: allocator pointer, begin pointer, end pointer, and
capacity pointer. These offsets are derived from the retail deserializer's
actual loads, stores, vector operations, and loop strides, not from PC layouts.

The PRX hooks this reserve save-data deserializer only when the title ID/version
match CUSA08661/02.11 and both the expected callsite bytes and function prologue
match. After the original deserializer returns, it applies the rare-fur seed
transformer to the expanded save-data object only when the menu preference is
enabled. The hook does not receive the larger live manager/actor objects. The
game's later consumption of the modified save-data object, and the resulting
fur change in spawned animals, still require PS4 hardware validation. An already
loaded reserve is not retroactively changed. The hook's memory validator checks
that every traversed vector is readable and that the animal array is writable.

## Seed generator confirmation

RVA `0xD97B80` contains the same MSVC LCG step used by the fur-seed helper:
multiply by `0x343FD`, add `0x269EC3`, then extract bits 16–30 from the
updated state. The game converts that mantissa to a float; the helper uses the
equivalent integer 15-bit roll for weighted table selection. This confirms the
random-number step in the 02.11 executable. The weighted species/fur tables
remain sourced from the MIT-licensed Waypoint scanner data, not extracted from
the PS4 EBOOT itself.
