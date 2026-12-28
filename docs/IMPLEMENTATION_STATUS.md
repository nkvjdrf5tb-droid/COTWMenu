# Implementation status

## Confirmed
- Target: CUSA08661, installed game version 02.11.
- Runtime target: PS4 14.05 with GoldHEN 2.4b19.x.
- GoldHEN PRX bootstrap and remote OpenOrbis cross-build workflow.
- Menu model with Animals, Player, Weapons, and Settings pages, plus a CPU-side 1920×1080 palette rasterizer and model-to-renderer view adapter.
- Menu state supports selection movement, visibility toggle events, and local toggle values.
- A worker reads the controller handle already opened by the game using `scePadGetHandle` / `scePadReadState`; it does not call `scePadInit` or `scePadOpen`.
- Physical R1 + Square and navigation button edges are translated into menu-model events.
- Menu state snapshots are mutex-protected for future renderer access.
- A bounded PM4 scanner reconstructs GNM color-target dimensions and base addresses from DCB context-register writes, including validated indirect-buffer chains.
- An ELF64 dynamic-relocation parser and v02.11-gated GNM flip hook are implemented. The hook can append a separate OSD8 compute DCB without editing the game's original DCBs; GPU completion markers guard reusable overlay resources. This path has passed SDK cross-build and host-side command-builder tests, but has not been validated on a PS4.

## Not implemented
- Hardware validation of the GPU compositor, PM4 descriptors, render-target format/tiling, and appended DCB on CUSA08661 v02.11.
- Reliable suppression of R1/Square and menu navigation buttons from the game's own input path.
- Suppression of menu button presses from the game (the pad observer currently leaves game input untouched).
- Verified COTW 02.11 gameplay function addresses and data bindings for animal/player/weapon actions.
- Verified live animal fur/seed discovery or animal modification.
- Working spawn, Great One, money, XP, or weapon-unlock actions.

## Safety and version rule
Do not describe a bootstrap or menu-model artifact as a working in-game menu. Do not write to game memory or enable game-changing actions until the relevant structures and addresses are verified against CUSA08661 v02.11. Never reuse offsets from older game versions.
