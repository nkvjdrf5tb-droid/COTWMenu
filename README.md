# COTWMenu

PS4 plugin project for **theHunter: Call of the Wild**.

- Target title ID: `CUSA08661`
- Target game version: `02.11`
- Console environment: PS4 14.05 / GoldHEN 2.4b19.x
- Intended install filename: `COTWMenu.sprx`

## Current stage

The plugin now contains a renderer-independent menu model: Animals, Player, Weapons, and Settings pages; selection navigation; a visibility toggle input event; and local toggle state. The intended menu-opening chord is **R1 + Square**.

This is not yet a visible in-game menu. The controller polling/input hook and full-screen GNM renderer are not connected. Game-changing actions (animal spawning, Great One controls, money, XP, and weapon unlocks) remain disabled until their CUSA08661 v02.11 bindings are verified. The menu model does not claim those actions work.

The exact v02.11 `eboot.bin` is required for game-specific reverse engineering. Older-version offsets must not be reused.

## Build

GitHub Actions builds the SPRX using the OpenOrbis PS4 toolchain and GoldHEN Plugin SDK. See the Actions artifacts for the output.
