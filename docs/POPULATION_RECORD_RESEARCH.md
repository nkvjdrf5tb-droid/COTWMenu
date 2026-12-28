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

The MIT-licensed Waypoint project documents a deterministic fur draw recovered by disassembling AnimalPopulationScanner.exe: one MSVC LCG step (`seed * 0x343FD + 0x269EC3`), 15-bit mantissa extraction, then a weighted lookup by species and gender. Its 127-species table and hash mapping are included in `src/fur_tables.c` with attribution. The lookup is suitable for seed prediction, but the vendor scanner is not the PS4 game executable; confirm table compatibility with CUSA08661 02.11 before using a predicted seed to mutate live state. A separate Great One fur table is available for Grey Wolf (nine 25-weight variants, total 225) and is exposed only as a pure seed lookup.

## Candidate live runtime mirrors (not verified)

`src/population_data.h` defines candidate C++ vector and animal/group/population/reserve layouts so the rare-fur helper can be host-tested. The vector mirrors assume the common 0x20-byte allocator/begin/end/capacity representation. The candidate group, population, and reserve sizes are hypotheses from reverse-engineering leads; they have not been confirmed against the PS4 CUSA08661 02.11 process. The helper is deliberately not called by plugin startup or the menu until a live reserve pointer and every structure offset are validated.

The pure transformer has two separate paths: ordinary rare-fur preference changes only animals with zero feature modifiers and no scripted flag; the Great One fur helper targets only records whose feature-modifier bit 0 is set, then assigns a Grey Wolf Great One seed for the requested variant. Both are host-tested against synthetic records only. Because bit 0 and the candidate runtime layouts are not validated on PS4 02.11, neither helper is called by plugin startup or the menu.

## Implementation constraints

1. Do not label a high trophy score as a Great One. Great One is a separate saved flag; score thresholds only classify medal potential.
2. Do not promise arbitrary rare-fur selection from a generic toggle. It needs a verified species/sex/fur-to-seed mapping or a confirmed live-game setter.
3. Same-size edits to a save record differ from editing a live in-memory animal object. This PRX has no verified 02.11 live animal pointer/structure offsets yet.
4. Do not resize animal arrays casually. ADF arrays use a relocation chain; growing a group requires rebuilding affected offsets and chain links. This menu does not attempt array resizing.
5. Any future save editor must work on a backup with the game closed, change only selected bytes, and verify the rewritten file before use.

## References

- `OtavioProcopio/great-cotw-one`, late-2026 save knowledge note: animal record layout, reported feature bit 0, same-size edits, and unknown seed-to-fur algorithm.
- `jlcuenca00/cotw-live-tracker`, read-only population scanner documentation: independent description of Great One/scripted flags and VisualVariationSeed, based on a different PC build.

These references are reverse-engineering leads, not proof that the same live memory layout or executable offsets apply to PS4 CUSA08661 version 02.11.
