# Reverse-engineering status

## Target

- Game: theHunter: Call of the Wild
- PS4 title ID: CUSA08661
- Target game version: 02.11 (Title ID CUSA08661)
- Console environment: PS4 14.05 with GoldHEN 2.4b19.2
- Intended plugin filename: COTWMenu.sprx

## Confirmed groundwork

- GoldHEN Plugin SDK source is available upstream and requires the OpenOrbis PS4 toolchain plus LLVM.
- The Android Termux environment does not contain the PS4 cross-toolchain binaries, so the repository uses GitHub Actions as the Linux build machine.
- ADF population parsing and fur rarity calculations have been verified separately using the Waypoint research project. Those are save-population results, not live in-game animal memory.

## Not solved yet

- No verified COTW 02.11 game-feature addresses or live animal-memory structures have been established. The branch now contains a guarded GNM submit observer and a CPU-side overlay rasterizer, but no GPU compositing path is connected yet.
- No live-animal fur/seed field has been confirmed for the PS4 build.
- The SPRX builds are SDK/observer artifacts only; no working in-game menu is being claimed at this stage.

## Build policy

Do not publish a placeholder SPRX or label an SDK test artifact as the menu. First validate the remote OpenOrbis/GoldHEN SDK build environment, then implement and test the actual plugin entry point, rendering/input path, and game-specific hooks.
