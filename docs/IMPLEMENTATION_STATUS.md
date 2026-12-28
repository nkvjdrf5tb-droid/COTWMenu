# Implementation status

## Implemented in source
- Target: CUSA08661, installed game version 02.11; runtime target PS4 14.05 with GoldHEN 2.4b19.x.
- GoldHEN PRX bootstrap and OpenOrbis cross-build workflow.
- Five-page menu model: Animals, Player, Weapons, Settings, and Extras.
- Full-screen 1920×1072 VOV palette renderer with enlarged typography, page headings, row selection, toggle state, and navigation hints.
- GPU-visible direct-memory ring for ten VOV frames, shader code, descriptor tables, and reusable DCB slots.
- OSD8 compute DCB builder with explicit compute group size, target cache synchronization, dispatch barrier, and completion timestamp.
- Bounded PM4 scanner that follows validated indirect-buffer chains and reconstructs color-target base, dimensions, format, and tile mode.
- Static analysis of the supplied v02.11 EBOOT's SCE jump-relocation table, yielding version-gated GOT offsets that are checked against resolved system exports before patching.
- Version-gated hooks for GNM flip submission, pad reads, VideoOut buffer registration, and the 02.11 reserve deserializer. The overlay path verifies that the scanned target matches the buffer selected for the pending flip.
- Flip-tail parser and tested submit-array splice helper. The game's final flip packet is moved after the overlay DCB; original game DCB bytes are not modified.
- R1 + Square menu toggle and controller navigation. When the pad import hook is available, menu controls are consumed before the game receives that pad sample.
- Fur seed calculation, 127-species/gender probability lookup, and deterministic rare-seed generation from a separate MIT-licensed vendor-scanner reverse-engineering project; compatibility with PS4 v02.11 is not yet confirmed.
- A bounds-checked population-vector transformer that preserves special/scripted animals; host tests exercise its seed changes without touching game memory.
- Host regression tests for the menu model, controller input, VOV renderer, PM4 scanner/flip-tail parser, ELF relocations, overlay DCB builder, DCB splice helper, fur tables, and population transformer.

## Not yet verified
- The GPU compositor, PM4 descriptors, cache behavior, scanout matching, and flip-tail splice have not yet been validated on a real PS4 running CUSA08661 v02.11.
- The pad and VideoOut import hooks have not yet been confirmed against the live game's loaded modules.
- No live player, weapon, money, XP, spawn, or Great One action bindings have been verified. The reserve deserializer and animal population structure offsets are the exception and are documented in the EBOOT research note.
- Rare-fur preference is currently local menu state only. The fur lookup and population transformer are not connected to a live reserve pointer. Candidate reserve/population type-dispatch paths were identified in the EBOOT. Disassembly shows a 0x98-byte runtime group stride and a 0x10C8-byte animal copy object versus ADF records of 0x30 and 0x20 bytes respectively, proving the compact ADF-derived structs are not live runtime layouts; the hook remains disabled. The population hook is deliberately disabled and excluded from the SPRX.
- Spawn, Great One, money, XP, and weapon-unlock actions remain disabled.

## Safety and version rule
Do not call the menu hardware-working until the full overlay has been validated on the target PS4. Do not write to game memory or enable game-changing actions until the relevant structures and addresses are verified against CUSA08661 v02.11. Never reuse offsets from older game versions.
