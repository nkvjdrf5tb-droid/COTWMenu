# COTWMenu

PS4 plugin project for **theHunter: Call of the Wild**.

- Target title ID: `CUSA08661`
- Target game version: `01.06`
- Console environment: PS4 14.05 / GoldHEN 2.4b19.2
- Intended install filename: `COTWMenu.sprx`

## Current stage

The repository now contains a real GoldHEN PRX entry point and a remote PS4 cross-build workflow. The first SPRX artifact is a **load/bootstrap test only**: it logs when GoldHEN loads and unloads it. It does not yet draw an in-game menu, hook COTW functions, or alter animal data.

The build is intentionally not labelled as a finished menu. Next engineering work is to establish a safe PS4 rendering/input path, then add the overlay and only later game-version-specific hooks.

The current CI workflow uses the repository Makefile and links the GoldHEN PRX startup object directly.

## Build

GitHub Actions builds the SPRX using the OpenOrbis PS4 toolchain and GoldHEN Plugin SDK. See the Actions artifacts for the output.
