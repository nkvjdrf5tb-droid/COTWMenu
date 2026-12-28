# COTWMenu

A PS4 GoldHEN plugin project for **theHunter: Call of the Wild** (CUSA08661).

## Goal

Build a real in-game menu plugin for the PS4 version of the game. The long-term research target includes animal information and rare-fur features.

## Current stage

The GitHub Actions workflow checks that the OpenOrbis PS4 toolchain can build the upstream GoldHEN hook SDK. This is a toolchain validation step only; it does **not** produce the COTW menu or an installable `COTWMenu.sprx`.

Game-specific rendering, controller input, and memory hooks still need to be reverse-engineered and verified for game version 01.06. No placeholder plugin will be presented as a working menu.

See [reverse-engineering status](docs/RESEARCH_STATUS.md).

## Target environment

- PS4 title ID: `CUSA08661`
- Game version observed: `01.06`
- GoldHEN: `2.4b19.2`
