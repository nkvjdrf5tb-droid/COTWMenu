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

The host-side transformer changes only ordinary records with zero feature modifiers and no scripted flag. It leaves known rare variants unchanged. It is tested on synthetic buffers only; it is not connected to the live plugin, and the menu's “Rare fur on reserve load” control remains a local preference. No game memory is currently modified.

## Implementation constraints

1. Do not label a high trophy score as a Great One. Great One is a separate saved flag; score thresholds only classify medal potential.
2. Do not promise arbitrary rare-fur selection from a generic toggle. It needs a verified species/sex/fur-to-seed mapping or a confirmed live-game setter.
3. Same-size edits to a save record differ from editing a live in-memory animal object. The v02.11 copy routines confirm the field offsets, but the reserve-load hook is only a source prototype and is not linked or installed in the SPRX.
4. Do not resize animal arrays casually. ADF arrays use a relocation chain; growing a group requires rebuilding affected offsets and chain links. This menu does not attempt array resizing.
5. Any future save editor must work on a backup with the game closed, change only selected bytes, and verify the rewritten file before use.

## References

- Community reverse-engineering notes on Great One save flags are treated as leads only; no third-party proprietary Great One tables are included.
- `jlcuenca00/cotw-live-tracker`, read-only population scanner documentation: independent description of Great One/scripted flags and VisualVariationSeed, based on a different PC build.

These references are reverse-engineering leads, not proof that the same live memory layout or executable offsets apply to PS4 CUSA08661 version 02.11.

## EBOOT runtime-layout cross-check (02.11)

The supplied EBOOT's type-hash dispatch and type-specific copy routines confirm
the runtime object sizes and field offsets. This is static disassembly evidence;
it does not mean the source-level population hook is active in the plugin:

- `AnimalData_5` hash `0xA0A39934` dispatches to the copy routine at RVA
  `0x001177340`. It copies exactly `0x20` bytes: gender at `+0x00`, weight
  at `+0x04`, score at `+0x08`, feature modifiers at `+0x0C`, scripted flag
  at `+0x0D`, `VisualVariationSeed` at `+0x10`, ID at `+0x14`, and map
  position at `+0x18/+0x1C`.
- `AnimalGroupData_5` hash `0xEDD94C0D` dispatches to the copy routine at RVA
  `0x001177390`. It expands the serialized `0x30`-byte group to a `0x50`-byte
  runtime group. Its animal vector contains `0x20`-byte animal records.
- `AnimalPopulationData_8` hash `0xA3DCC35F` dispatches to the copy routine at
  RVA `0x00118F650`. It expands the serialized `0x60`-byte population record
  to a `0xA0`-byte runtime object. The copy routine confirms the groups vector
  at `+0x08`, repopulate-data vector at `+0x28`, score/count/revision at
  `+0x48/+0x4C/+0x50`, group-to-warren vector at `+0x58`, skip counter at
  `+0x78`, and conditions vector at `+0x80`.
- `AnimalPopulationReserveData_9` hash `0x480C5171` is dispatched at RVA
  `0x001099C14` to the copy routine at RVA `0x00118F790`. It expands the
  serialized `0x30`-byte reserve root to a `0x50`-byte runtime object, with
  populations vector at `+0x08`, hunting-pressure vector at `+0x28`,
  reserve seed at `+0x48`, and atypicals cooldown at `+0x4C`. Population
  elements expand from `0x60` to `0xA0` bytes.

The structures in `src/population_data.h` match these EBOOT copy sizes and
field offsets, with compile-time assertions. The PRX links a version-gated hook
that checks the exact type-dispatch callsite bytes and function prologue before
patching the reserve-copy routine. When enabled in the menu, the hook can:

- Set the externally researched Great One bit (bit 0) on at most one eligible
  male Grey Wolf record per reserve. The Grey Wolf hash `0xD15DFA04` is present in
  the supplied population exports. This is explicitly experimental: bit 0 is independently used as the Great One
  flag by the open-source Universal Save Editor and great-cotw-one research,
  and Great One trophy generation is male-only in that research. The PS4 v02.11
  spawn result has not been hardware-validated. References: `Lucasifium/
  universal-save-editor` (`src/fmt/adf_pop.rs`) and `OtavioProcopio/
  great-cotw-one` (`research/reference/pop.py`).
- Generate rare fur seeds for ordinary unflagged animals. The pass runs after
  Great One marking and skips every feature-modified or scripted record.

Both actions are opt-in and default off. If the title/version/callsite/prologue
checks fail, the hook remains inactive and the menu reports the options as
local-only. The fur-weight table comes from a separate reverse-engineered
scanner project and still requires in-game validation on PS4.
