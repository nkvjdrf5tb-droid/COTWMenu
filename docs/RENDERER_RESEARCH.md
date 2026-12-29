# Renderer research

## Confirmed overlay reference

`Faultz/libpsrender` is a working PS4 GNM in-game overlay framework. Its documented PRX sample initializes MinHook, creates a GNM renderer, and runs a user frame callback from the game's flip path. The PS4 backend hooks `sceGnmSubmitAndFlipCommandBuffers` (and workload/video-out variants), discovers the active render target by scanning PM4 command buffers, and splices the overlay draw command buffer before the game's flip packet. This is the correct class of integration for a full-screen menu; a separate notification-only PRX is not.

Reference repository: https://github.com/Faultz/libpsrender

## Why it cannot be dropped into this build unchanged

The reference project currently builds with Visual Studio and the proprietary ORBIS SDK. It includes the Sony C++ GNM/Gnmx interfaces (`gnm.h`, `gnmx.h`), GpuAddress and ShaderBinary libraries, plus libpsutil, MinHook and StubMaker. The current COTWMenu CI uses the OpenOrbis toolchain. Its public headers expose the lower-level GNM C API, but the checked toolchain tree does not provide the same `gnmx.h` C++ interface. The reference PSSL shader source also depends on the ORBIS shader compiler.

Therefore, copying the reference sources into this OpenOrbis C build would not produce a valid renderer without a port and shader pipeline.

## Viable next engineering path

1. Port the minimal PS4 GNM flip-hook/render-target-discovery path to the APIs available in OpenOrbis, or move the build to an ORBIS SDK environment if available.
2. Keep the hook fail-closed: if the flip function, target, buffer slot, or command-buffer splice cannot be validated, forward the game's original submit unchanged.
3. Observe both ordinary GNM submit entry points (`sceGnmSubmitCommandBuffers` and its workload variant) while the menu is open. The flip submit often contains only PrepareFlip; the latest render-target registers must be captured from the preceding ordinary scene submit, then cross-checked against the registered VideoOut buffer for the pending display index. This observer is read-only and rate-limited.
4. Use a verified PS4 shader-binary pipeline. The public `PS4-OpenGNM/opengnm-psbc` project documents SPIR-V-to-GNM shader binary generation and OpenOrbis cross-compilation, including hardware-validated PS4 vertex/pixel shader output. It may provide a route around the proprietary PSSL compiler, but it is not yet integrated here.
5. Connect the existing menu model and R1 + Square input adapter to the renderer callback only after the flip hook is proven.

Shader compiler reference: https://github.com/PS4-OpenGNM/opengnm-psbc

## Version boundary

The renderer reference solves the generic overlay problem; it does not provide COTW game-data offsets. Any animal, player, weapon, fur, or spawn modification still requires independent verification against CUSA08661 v02.11.

### Retail PrepareFlip packet signature

The splice point is now matched to the public `Faultz/libpsrender` GNM path:
the final DCB must end in a 64-dword packet with header `0xC03E1000`, and
word 1 must be one of `0x68750777`, `0x68750778`, `0x68750780`, or
`0x68750781`. The overlay DCB carries those final 64 dwords after its compositor
commands. Its GPU completion EOP is inserted before the copied PrepareFlip
packet, so the required 64-dword packet remains at the very end of the final
DCB. Type-2 NOPs are inserted before the EOP as needed to keep the complete DCB
32-byte sized. Placing the EOP after PrepareFlip makes the driver reject the
submit and can hang the game. The original final DCB is truncated before the packet. This
avoids guessing a variable-length PM4 packet boundary. If the signature is
absent, the original submit is forwarded unchanged.
Reference implementation: https://github.com/Faultz/libpsrender/blob/main/libpsrender/source/renderer/render_context.cpp

### OSD8 shader binding contract

The palette compositor follows the public `vcfg-labs/vcfg` OSD8 shader
contract: T#current at byte offset `0x20`, T#output at `0x40`, palette
buffer at `0x200`, pixel-index buffer at `0x210`, and four config dwords at
`0x220`. The local command builder uses matching dword offsets (8, 16, 128,
132, and 136). The shader dispatch uses 8x8 pixel groups and the image
descriptor's actual width/height bounds-check stores. The CPU canvas is
1920x1072 (16-row aligned); it fits a 1080p target at native width with a
4px top and bottom margin, avoiding the downscale that an 1088px canvas would require.
Reference shader source:
https://github.com/vcfg-labs/vcfg/blob/main/overlay/osd8.ll
