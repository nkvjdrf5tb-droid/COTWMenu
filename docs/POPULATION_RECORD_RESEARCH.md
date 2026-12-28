# Population record research for COTW 02.11

This note records save-format details relevant to future animal controls. It is not a runtime address map and does not authorize writes to the live game process.

## Verified from the supplied population exports

The 23 supplied `animal_population_N` files share a common ADF schema. Seven contain populated reserves; sixteen are valid empty population files. The populated files use:

- `AnimalPopulationReserveData_9`: 48-byte root structure.
- `AnimalPopulationData_8`: 96-byte species-population structure.
- `AnimalGroupData_5`: 48-byte group structure.
- `AnimalData_5`: 32-byte animal record.
- Animal fields: gender byte +0, weight float +4, score float +8, feature-modifier byte +12, scripted byte +13, visual-variation seed +16, ID +20, and map position +24.

All 26,960 animal records across the seven populated exports have a zero feature-modifier byte. These exports therefore do not demonstrate the meaning of any feature-modifier bit and contain no positive Great One examples for local validation.

## External format findings (not independently validated on PS4 02.11)

Community research projects report that bit 0 of `FeatureModifiers` represents the Great One flag and that changing this bit in an existing 32-byte record is a same-size population edit. A separate read-only tracker describes the field as containing Great One/scripted flags. Treat this as a strong research lead, not a verified runtime feature for this plugin.

The MIT-licensed Waypoint project documents a deterministic fur draw recovered by disassembling AnimalPopulationScanner.exe: one MSVC LCG step (`seed * 0x343FD + 0x269EC3`), 15-bit mantissa extraction, then a weighted lookup by species and gender. Its 127-species table and hash mapping are included in `src/fur_tables.c` with attribution. The lookup is suitable for seed prediction, but the vendor scanner is not the PS4 game executable; confirm table compatibility with CUSA08661 02.11 before using a predicted seed to mutate live state.

## Runtime layout from static v02.11 EBOOT disassembly

The version-matched EBOOT contains a type-hash dispatcher branch for reserve root
hash `0x480C5171` that calls the reserve deserializer at RVA `0x00118F790`
from callsite RVA `0x001099C14`. The deserializer's output loops and field writes
statically establish a 0x20-byte allocator/begin/end/capacity vector, a 0x50-byte
group-record stride, a 0xA0-byte population-record stride, and a 0x20-byte
animal-record stride. The
animal copy includes `VisualVariationSeed` at +0x10. These facts describe the reserve-file deserializer's output records and are
version-matched static disassembly, not runtime instrumentation. They must not
be confused with separate live manager/actor copy structures seen elsewhere in
the EBOOT (including a 0x98-byte group object and a 0x10C8-byte animal copy
object); no proven pointer/data-flow bridge connects those objects to the
reserve-file output arrays.

`src/population_data.h` mirrors those statically reconstructed output layouts so
the transformer can be host-tested. The function hook remains deliberately
disabled and excluded from the SPRX: we have not confirmed on hardware that this
deserialized object is the retained live population manager data consumed by the
spawn system, nor that changing the seed at this point changes the spawned animal.

The transformer changes only ordinary animals with zero feature modifiers and no scripted flag. It leaves rare variants unchanged and is applied only when the user enables “Rare fur on reserve load”. It runs after a reserve has been deserialized; it does not retroactively change animals in a reserve that was already loaded before the toggle was enabled.

## Implementation constraints

1. Do not label a high trophy score as a Great One. Great One is a separate saved flag; score thresholds only classify medal potential.
2. Do not promise arbitrary rare-fur selection from a generic toggle. It needs a verified species/sex/fur-to-seed mapping or a confirmed live-game setter.
3. Same-size edits to a save record differ from editing a live in-memory animal object. The reserve-load hook writes only the confirmed runtime `VisualVariationSeed` field after the 02.11 deserializer returns.
4. Do not resize animal arrays casually. ADF arrays use a relocation chain; growing a group requires rebuilding affected offsets and chain links. This menu does not attempt array resizing.
5. Any future save editor must work on a backup with the game closed, change only selected bytes, and verify the rewritten file before use.

## References

- Community reverse-engineering notes on Great One save flags are treated as leads only; no third-party proprietary Great One tables are included.
- `jlcuenca00/cotw-live-tracker`, read-only population scanner documentation: independent description of Great One/scripted flags and VisualVariationSeed, based on a different PC build.

These references are reverse-engineering leads, not proof that the same live memory layout or executable offsets apply to PS4 CUSA08661 version 02.11.

## EBOOT runtime-layout cross-check (02.11)

Static disassembly of the supplied EBOOT exposes the ADF type-hash dispatch:

- `AnimalPopulationReserveData_9` hash `0x480C5171` is tested at RVA
  `0x00109DC14`; the branch calls a type-specific routine at RVA
  `0x001193790`.
- `AnimalPopulationData_8` hash `0xA3DCC35F` is tested at RVA
  `0x0010A1031`; the branch calls a type-specific routine at RVA
  `0x001193650`.
- The latter routine allocates/copies the population's group array using a
  `0x98`-byte element stride. The ADF-serialized `AnimalGroupData_5` record is
  only `0x30` bytes. This proves that the live runtime group object is not the
  serialized ADF record with a simple pair of vector pointers added.
- `AnimalData_5` hash `0xA0A39934` dispatches to a copy routine at RVA
  `0x00117B340`. The routine copies a `0x10C8`-byte object (the first
  `0xC8` bytes field-by-field, followed by a `0x1000`-byte tail). The ADF
  animal record is only `0x20` bytes. The runtime animal array stride is
  therefore not the ADF record size; the exact nested field map still needs
  analysis.
- The reserve copy path also handles additional vector members at source
  offsets `+0x58/+0x60` and `+0x78/+0x80`; the complete live object map and
  nested animal element stride are not yet established.

Consequently, the compact structures in `src/population_data.h` are only
ADF-derived placeholders for host-side transformation tests. They are not
validated runtime structures and must never be passed a live game pointer.
The population hook remains disabled and excluded from the SPRX. Do not enable
it until the complete type-specific copy/deserialization paths and all nested
vector/element layouts have been mapped from this exact EBOOT.
