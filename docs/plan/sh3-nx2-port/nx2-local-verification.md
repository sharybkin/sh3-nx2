# NX2 local verification

- Final pinned Docker builds: `sh tools/build-switch2.sh probes` and `game` succeeded; logs: `build/nx2-probes-final.log`, `build/nx2-game-final.log`. Game build reported no work to do.
- All three NROs have NRO0, MOD0, OUN0 and platform field 2. SHA256 manifests: `build/switch2-probes/SHA256SUMS`, `build/switch2-game/SHA256SUMS`.
- Game NRO SHA256: `6a54ca9e2e640a04b33903baeb67e71ee6c27ab2d06beca8a22d0378ff0168e4`.
- Configured input SHA256 matches `game/sh3.exe`: `7b21702a4ad137d3e1855791b7e48bd8cf4f9a348a590b2f4828c98bdace47a4` (3338240 bytes).
- Game map references `/opt/devkitpro/portlibs/switch2/lib/libouncevk-gl.a`; build flags include `-mcpu=cortex-a78c+crypto`, `__SWITCH2__`, and PIE. Further archive provenance and old-library exclusion remain unverified.
- Probe source contains staged logging, timeout/fatal paths, and PASS markers. No console execution was performed.
- `git diff --check` passed. Bounds/lifter tests were not run in this verification.

## Independent follow-up

- `cc -std=c11 -Wall -Wextra -Werror tests/nx2_bounds.c -o build/nx2-bounds && build/nx2-bounds` passed in the pinned Docker image.
- Full `pytest -q tools/recomp` in the candidate: 457 passed, 16 failed, 96 subtests passed. The same 16 failures occur on unchanged `ff483a6` in the identical image (456 passed, 96 subtests passed). No newly failing test was observed. Logs: `build/lifter-regression.log` and `build/reference/build/lifter-regression.log`.
- All three linker maps load `/opt/devkitpro/libounce/lib/libnx.a` and `libounce.a`. GL and game additionally load `portlibs/switch2/lib/libEGL.a` and `libouncevk-gl.a`, with `portlibs/switch/lib/libSDL2.a` as the supported SDL2 portlib. No Switch 1 `libnx`, `libEGL`, `libglapi` or `libdrm_nouveau` archive appears in the NX2 map LOAD entries.

## After review fixes

- Updated memory and graphics diagnostics both rebuilt successfully (14/14 build steps) with the pinned image. `build/nx2-probes-reviewed.log`. SHA-256: memory `a00ffa9e696b258b72ade37891c65bc8791e16686ab14e463c1386192aaba432`, graphics `894f7ea49d1f73a305d88a28cf5a35b30f292bd5d9e5dc44594a02522f9c2d0d`.
- Updated C bounds test passed. `tests/test_regen_manifest.py` passed two tests. An isolated synthetic SD packaging test passed correct directory layout, replacement of changed same-size binaries, and rejection of altered EXE, build manifest and NRO. These results precede device tests.
- Full regeneration completed with 11977/11981 functions (0 failed), 307 unresolved stub targets. Manifest binds the unmodified New Edition EXE to 52 generated files. The reviewed game rebuilt all changed objects and linked successfully (`build/nx2-game-reviewed.log`), SHA-256 `4fd441167267fe3ffee2ba42313fac77690a40499f004a31f60c5534afbc7035`, size 46,063,672 bytes. All three final NROs have NRO0/MOD0/OUN0 platform=2/version=1.
- Independent critic review of the final source corrections returned `pass`: timer shutdown joins kernel threads, generated-input and intermediate identity are validated, and native copies/conversions validate their spans. Actual execution on Switch 2 remains pending.
- Local SD staging `dist/sh3-nx2-sd` generated successfully from the installed New Edition. The output contains three final NROs (hashes match), the input EXE (SHA-256 matches), 115 data files (8,704,042,256 bytes, relative paths and sizes match source) and empty `savedata/`. It is ignored by Git and intended for the user's own console only.
