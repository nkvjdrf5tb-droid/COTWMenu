# Implementation status

## Confirmed
- Target: CUSA08661, installed game version 01.06.
- Runtime target: PS4 14.05 with GoldHEN 2.4b19.2.
- GoldHEN SDK static library builds successfully on the GitHub Actions Linux runner.
- The repository now has a module_start/module_stop PRX bootstrap and a workflow intended to produce COTWMenu.sprx.

## Not implemented
- In-game drawing/overlay.
- Controller navigation and menu input.
- COTW 1.06 function addresses or graphics hooks.
- Live animal fur/seed discovery or animal modification.

## Rule
Do not describe a bootstrap artifact as a working menu. Validate that it loads on the target PS4 before adding the renderer and input layer. Do not write to game memory until the relevant structures and addresses are verified.
