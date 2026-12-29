# COTWMenu

PS4 plugin project for **theHunter: Call of the Wild**.

- Target title ID: `CUSA08661`
- Target game version: `02.11`
- Console environment: PS4 14.05 / GoldHEN 2.4b19.x
- Intended plugin filename: `COTWMenu.sprx`

## Current implementation

The source now contains a full-screen 1920×1072 menu renderer, five navigation pages, local rare-fur and wolf-priority preferences, a GPU-visible frame ring, the OSD8 compute compositor, controller navigation, and a GNM flip hook. The hook scans the game's command buffers, verifies the active color target against the registered VideoOut buffer for the pending flip, then inserts the overlay work before the original flip packet. The menu-opening chord is **R1 + D-pad Right**.

This implementation has passed host-side regression tests and the remote PS4 SDK build, but it has **not yet been validated on a real PS4**. It is not being presented as a confirmed working in-game menu until the GPU path, scanout match, and input interception are verified on CUSA08661 v02.11.

Opt-in rare-fur and experimental one-Great-One-male-wolf-per-reserve actions are wired to the version/signature-gated v02.11 reserve-deserializer hook. Their in-game results still need PS4 hardware validation. Player boosts and weapon unlocks are deliberately offline/unavailable: the saved ADF offsets are serialized-format offsets, not proven runtime object offsets. Perk points, level edits, general animal spawning, and other Great One controls also remain disabled until their game-specific bindings are verified. Do not reuse older-version offsets.

## Build

GitHub Actions builds the GoldHEN PRX using the OpenOrbis PS4 toolchain and GoldHEN Plugin SDK. The CI artifact is named `COTWMenu.sprx` to match the GoldHEN `plugins.ini` entry. It is a development build, not a hardware-validated release.

## EBOOT offset verification

The GNM, PAD, and VideoOut import slots are verified against the decrypted CUSA08661 v02.11 EBOOT. To repeat the check with that exact EBOOT file:

```sh
python3 tools/verify_eboot_offsets.py /path/to/decrypted/eboot.bin
```

The verifier checks the EBOOT SHA-256, resolves the three SCE import NIDs through the JMPREL table, and confirms the relocation offsets used by the plugin. A different EBOOT hash is rejected so offsets are not silently reused across game updates.
