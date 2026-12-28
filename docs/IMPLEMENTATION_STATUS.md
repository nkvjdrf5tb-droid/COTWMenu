# Implementation status

## Confirmed
- Target: CUSA08661, installed game version 02.11.
- Runtime target: PS4 14.05 with GoldHEN 2.4b19.x.
- GoldHEN PRX bootstrap and remote OpenOrbis cross-build workflow.
- Renderer-independent menu model with Animals, Player, Weapons, and Settings pages.
- Menu state supports selection movement, visibility toggle events, and local toggle values.
- Intended open chord: R1 + Square.

## Not implemented
- Full-screen in-game renderer / GNM presentation hook.
- Controller polling and mapping from the physical R1 + Square chord to the menu input event.
- COTW 02.11 function addresses or graphics hooks.
- Verified live animal fur/seed discovery or animal modification.
- Working spawn, Great One, money, XP, or weapon-unlock actions.

## Safety and version rule
Do not describe a bootstrap or menu-model artifact as a working in-game menu. Do not write to game memory or enable game-changing actions until the relevant structures and addresses are verified against CUSA08661 v02.11. Never reuse offsets from older game versions.
