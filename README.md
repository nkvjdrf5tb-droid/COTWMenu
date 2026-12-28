# COTWMenu

PS4 plugin project for **theHunter: Call of the Wild**.

- Target title ID: `CUSA08661`
- Target game version: `02.11`
- Console environment: PS4 14.05 / GoldHEN 2.4b19.x
- Intended install filename: `COTWMenu.sprx`

## Current stage

The plugin now contains a renderer-independent menu model: Animals, Player, Weapons, and Settings pages; selection navigation; and local toggle state. A worker waits for the game to initialize, then reads the controller handle already opened by the game (it does not call `scePadInit` or `scePadOpen`) and translates **R1 + Square** plus menu navigation into model input events.

This is not yet a visible in-game menu. The GNM full-screen renderer and render-submit hook are not connected. The controller is currently observed, not intercepted, so button presses still reach the game. Game-changing actions (animal spawning, Great One controls, money, XP, and weapon unlocks) remain disabled until their CUSA08661 v02.11 bindings are verified. Game-changing actions (animal spawning, Great One controls, money, XP, and weapon unlocks) remain disabled until their CUSA08661 v02.11 bindings are verified. The menu model does not claim those actions work.

The exact v02.11 `eboot.bin` is required for game-specific reverse engineering. Older-version offsets must not be reused.

## Build

GitHub Actions builds the SPRX using the OpenOrbis PS4 toolchain and GoldHEN Plugin SDK. See the Actions artifacts for the output.
