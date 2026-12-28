# Reverse-engineering status

## Target

- Game: theHunter: Call of the Wild
- PS4 title ID: CUSA08661
- Target game version: 02.11
- Console environment: PS4 14.05 with GoldHEN 2.4b19.x
- Intended plugin filename: COTWMenu.sprx

## Confirmed groundwork

- GoldHEN Plugin SDK and OpenOrbis remote build are available.
- The repository contains a full-screen VOV CPU renderer, OSD8 compute shader binary/source, GPU-visible ring allocation, PM4 target scanner, GNM flip hook, and flip-tail DCB splice path.
- VideoOut buffer registration is hooked so the renderer can verify that the scanned render target matches the buffer selected for the pending flip.
- Controller input is routed through the game's existing pad read path when the import hook is available; the fallback reader does not call scePadInit or scePadOpen.
- ADF population parsing and fur rarity calculations were researched separately. Those are save-population results, not proof of live in-game animal memory layout.

## Not solved yet

- The full-screen GPU overlay has not yet been exercised on a physical PS4. The PM4 descriptors, cache barriers, target format/tiling checks, VideoOut buffer match, and flip-tail splice still need hardware validation.
- The live game import hooks for GNM, VideoOut, and pad reads have not been confirmed against CUSA08661 v02.11.
- No verified game-feature addresses or live animal-memory structures have been established.
- No live-animal fur/seed field has been confirmed.
- Rare-fur selection is only a local menu toggle. Spawn, Great One, money, XP, and weapon-unlock actions remain disabled.

## Build policy

Do not publish a placeholder SPRX or label an SDK test artifact as a working in-game menu. Keep game-changing actions disabled until their data structures and addresses are verified against CUSA08661 v02.11.
