# Implementation status

## Implemented in source
- Target: CUSA08661, installed game version 02.11; runtime target PS4 14.05 with GoldHEN 2.4b19.x.
- GoldHEN PRX bootstrap and OpenOrbis cross-build workflow.
- Five-page menu model: Animals, Player, Weapons, Settings, and Extras.
- Full-screen 1920×1072 VOV palette renderer with enlarged typography, page headings, row selection, toggle state, and navigation hints.
- GPU-visible direct-memory ring for eight VOV frames, shader code, descriptor tables, and reusable DCB slots.
- OSD8 compute DCB builder with explicit compute group size, target cache synchronization, dispatch barrier, and completion timestamp.
- Bounded PM4 scanner that follows validated indirect-buffer chains and reconstructs color-target base, dimensions, format, and tile mode.
- Static analysis of the supplied v02.11 EBOOT's SCE jump-relocation table, yielding version-gated GOT offsets that are checked against resolved system exports before patching.
- Version-gated hooks for GNM flip submission, ordinary GNM submits (regular and workload variants, discovered from the retail ELF import table), pad reads, and VideoOut buffer registration. The ordinary-submit observer is read-only, rate-limited, and only scans while the menu is open; its pending render target is cross-checked against the VideoOut buffer selected for the flip.
- Flip-tail parser and tested submit-array splice helper. The game's final 64-dword PrepareFlip packet is kept at the very end of the final DCB, with the overlay completion EOP placed immediately before it and Type-2 NOP padding preserving 32-byte DCB size alignment; original game DCB bytes are not modified.
- R1 + Square menu toggle and controller navigation. The independent pad poller remains active alongside the optional game pad-import hook; the hook consumes menu controls before the game receives that sample.
- Fur seed calculation, 127-species/gender probability lookup, and deterministic rare-seed generation from a separate MIT-licensed vendor-scanner reverse-engineering project; compatibility with PS4 v02.11 is not yet confirmed.
- A bounds-checked population-vector transformer that preserves feature-modified/scripted records, plus a version- and signature-gated reserve-deserializer hook for opt-in rare-fur seeds and one experimental male Grey Wolf Great One flag per reserve.
- Host regression tests for the menu model, controller input, VOV renderer, PM4 scanner/flip-tail parser, ELF relocations, overlay DCB builder, DCB splice helper, fur tables, and population transformer.

## Not yet verified
- The GPU compositor, PM4 descriptors, cache behavior, scanout matching, and flip-tail splice have not yet been validated on a real PS4 running CUSA08661 v02.11.
- The pad and VideoOut import hooks have not yet been confirmed against the live game's loaded modules.
- The reserve hook is signature/version gated but has not been validated on a real PS4. Player-profile work is offline-only: the ADF schema offsets are serialized offsets, not runtime C++ object offsets. No player profile hook or weapon unlock write is linked into the PRX. The experimental Great One toggle sets bit 0 of `FeatureModifiers.Flags` on at most one male Grey Wolf record per reserve; the mapping to a Great One spawn on PS4 v02.11 is not yet hardware-validated. Weapon and general spawn bindings remain unverified.
- Rare-fur seed mutation is now wired to the reserve deserializer at RVA `0x00118F790` and is opt-in (off by default). The hook checks the CUSA08661 02.11 process identity plus exact prologue and callsite bytes before patching. EBOOT disassembly confirms the compact reserve/population/group/animal layouts (`0x50/0xA0/0x50/0x20`) and four-pointer vectors. However, the fur tables originate from the PC scanner project, and their exact compatibility with PS4 02.11 spawn-time fur selection has not yet been confirmed on hardware. Treat the toggle as experimental; it applies during reserve load, not immediately to already-loaded animals.
- Perk points, level changes, player boosts, weapon unlocks, general spawn controls, and non-wolf Great One controls remain disabled. Player profile ADF offsets are documented for offline research only and are not treated as runtime offsets.

## Safety and version rule
Do not call the menu hardware-working until the full overlay and reserve hook have been validated on the target PS4. The rare-fur and experimental one-Great-One-wolf writes are opt-in and version/signature gated; player profile and weapon actions remain offline until runtime layouts and IDs are proven. Never reuse offsets from older game versions.
