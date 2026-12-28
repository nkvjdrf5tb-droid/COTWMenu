# COTWMenu

PS4 plugin project for **theHunter: Call of the Wild**.

- Target title ID: `CUSA08661`
- Target game version: `02.11`
- Console environment: PS4 14.05 / GoldHEN 2.4b19.x
- Intended install filename: `COTWMenu.sprx`

## Current stage

The repository contains a GoldHEN PRX entry point and a remote PS4 cross-build workflow. The current SPRX artifact is a **load/bootstrap test only**. It does not yet draw an in-game menu, hook COTW functions, or alter animal data.

The next required engineering input is the exact `eboot.bin` from game version 02.11. Game-specific hooks and offsets must be reverse-engineered and checked against that executable; older-version offsets must not be reused.

## Build

GitHub Actions builds the SPRX using the OpenOrbis PS4 toolchain and GoldHEN Plugin SDK. See the Actions artifacts for the output.
