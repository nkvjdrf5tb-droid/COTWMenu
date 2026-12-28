# COTWMenu

PS4 plugin project for **theHunter: Call of the Wild**.

- Target title ID: `CUSA08661`
- Target game version: `02.11`
- Console environment: PS4 14.05 / GoldHEN 2.4b19.x
- Intended plugin filename: `COTWMenu.prx`

## Current implementation

The source now contains a full-screen 1920×1072 menu renderer, five navigation pages, local rare-fur and wolf-priority preferences, a GPU-visible frame ring, the OSD8 compute compositor, controller navigation, and a GNM flip hook. The hook scans the game's command buffers, verifies the active color target against the registered VideoOut buffer for the pending flip, then inserts the overlay work before the original flip packet. The menu-opening chord is **R1 + Square**.

This implementation has passed host-side regression tests and the remote PS4 SDK build, but it has **not yet been validated on a real PS4**. It is not being presented as a confirmed working in-game menu until the GPU path, scanout match, and input interception are verified on CUSA08661 v02.11.

Opt-in rare-fur and experimental one-Great-One-male-wolf-per-reserve actions are wired to the version/signature-gated v02.11 reserve-copy hook. Money, XP, and skill-point minimum boosts are wired to a separate version/signature-gated `PlayerProfileData_22` copy hook. All toggles default off, never lower higher existing values, and still need PS4 hardware validation. Perk points, level edits, general animal spawning, other Great One controls, and weapon unlocks remain disabled until their game-specific bindings are verified. Do not reuse older-version offsets.

## Build

GitHub Actions builds the GoldHEN PRX using the OpenOrbis PS4 toolchain and GoldHEN Plugin SDK. The CI artifact is a development build, not a hardware-validated release.
