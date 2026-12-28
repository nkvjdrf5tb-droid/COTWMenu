# Implementation status

## Confirmed
- Target: CUSA08661, installed game version 02.11.
- Runtime target: PS4 14.05 with GoldHEN 2.4b19.x.
- GoldHEN PRX bootstrap and remote OpenOrbis cross-build workflow.
- Menu model with Animals, Player, Weapons, and Settings pages, plus a CPU-side 1920×1080 palette rasterizer and model-to-renderer view adapter.
- Menu state supports selection movement, visibility toggle events, and local toggle values.
- Controller input supports a fallback reader for the game-owned pad handle (`scePadGetHandle` / `scePadReadState`) and a version-gated import hook on the game's `scePadReadState` call; it does not call `scePadInit` or `scePadOpen`.
- Physical R1 + Square and navigation button edges are translated into menu-model events; when the game pad import hook is available, menu buttons are masked before the game receives that pad sample.
- Menu state snapshots are mutex-protected for the renderer.
- A CPU-side fur lookup and bounded seed search are implemented using the MIT Waypoint project's per-species/per-gender tables and documented MSVC LCG draw. This predicts fur from a serialized seed; it is not a live-animal setter and table compatibility with PS4 02.11 still needs validation.
- A bounded PM4 scanner reconstructs GNM color-target dimensions and base addresses from DCB context-register writes, including validated indirect-buffer chains.
- An ELF64 dynamic-relocation parser and v02.11-gated GNM flip hook are implemented. The hook can append a separate OSD8 compute DCB without editing the game's original DCBs; GPU completion markers guard reusable overlay resources. This path has passed SDK cross-build and host-side command-builder tests, but has not been validated on a PS4.

## Not implemented
- Hardware validation of the GPU compositor, PM4 descriptors, render-target format/tiling, and appended DCB on CUSA08661 v02.11.
- Hardware validation that the pad import hook is found and correctly consumes menu buttons in CUSA08661 v02.11.
- Verified COTW 02.11 gameplay function addresses and data bindings for animal/player/weapon actions.
- Verified live animal fur/seed discovery or animal modification.
- Working spawn, Great One, money, XP, or weapon-unlock actions.

## Safety and version rule
Do not describe a bootstrap or menu-model artifact as a working in-game menu. Do not write to game memory or enable game-changing actions until the relevant structures and addresses are verified against CUSA08661 v02.11. Never reuse offsets from older game versions.
