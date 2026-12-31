# Patches over melonDS

- Upstream: `https://github.com/melonDS-emu/melonDS`, common base `906e9ebb27da8c6a715cd7abab4abfe8a8d29427` (branch `upstream` here).
- Start of `main`: `a281d81581512b8db34d46bf8f4c7eb2c5bde99d`, from `feat/nds-stream-host` of `rebitplay/melonDS` (the web cores).
- `feat/recore-1x` of that repository is for WebAssembly and is never merged here.

Add a line for every change to `src/`, and for every fix taken from the web repository (`git cherry-pick -x`).

## Taken over with `a281d815` (22 commits)

| Group | Commits | Here |
| --- | --- | --- |
| Several consoles, `md_*`, checkpoints | `b317bdd2` `99614b82` `412bede9` `00825476` `56d662b8` `bd45d16e` | used |
| Consoles in parallel, Android SDK | `e6e1139c` `247d57ac` | runtime used; `rebit/android-sdk` is only a reference |
| Cooperative build for WebViews | `a7067f94` `0cb05783` `de13b061` | off |
| Rollback | `7ebfebf0` `93bdb76e` `ca6d0078` `a16f5acc` | off |
| Faster deterministic WebAssembly | `48529110` | its dispatch is for Emscripten only |
| Download Play, waiting for radio replies | `f4415e18` `21abbb21` | the wait is used, Download Play is not |
| Own cartridge per seat, stream host, nicknames | `fd0dbc50` `934f689b` `a281d815` | not used |
| Merge of upstream | `af1c8a5b` | |

## Made here

M0 changes nothing in `src/` or `rebit/emscripten`. It adds `rebit/include`, `rebit/native`, `rebit/scripts` and `rebit/checks`.

M1, all of it covered by `rebit/tests` (`rebit/scripts/host.sh`); two consoles give the same state hash as before.

| # | Change | Where |
| --- | --- | --- |
| P1 | `DynamicLibrary_*` really load, so the JIT's memory on Android comes from `ASharedMemory_create`. Without shared memory or without 8 GB of address space a console gets plain memory and runs the interpreter. A crash that is not the JIT's own goes on to the handler from before; ours used to fail in it, or to return into the same fault for ever | `src/ARMJIT_Memory.*`, `src/ARMJIT.*`, `src/NDS.*` (constructors may throw), `platform.cpp` |
| P2 | One console, run on the caller's thread | `melonds_dual.cpp` |
| P3 | JIT or interpreter for each load. `jit_probe.cpp` runs a small piece of generated code first; where that fails the interpreter runs | `melonds_dual.cpp`, `jit_probe.cpp` |
| P4 | A dropped frame barrier is a fault: no more frames until a checkpoint is imported | `melonds_dual.cpp` |
| P5 | `md_screens` hands out the renderer's own pictures, BGRA | `melonds_dual.cpp` |
| P6 | `md_save_generation`; the save is no longer copied with every write | `melonds_dual.cpp`, `platform.cpp` |
| P7 | `md_set_log` | `platform.cpp` |

Also new: a clock from the app, reset, and one console's state. The JIT on ARM64 has not run on a phone yet.

## Native frame performance

| # | Change | Where |
| --- | --- | --- |
| P8 | Walk only set bits of the event mask, retaining slot order and the per-pass snapshot | `src/NDS.cpp` |
| P9 | Fill horizontal window spans, fetch aligned text rows outside mosaic, inline pixel writes and bypass inactive color effects | `src/GPU2D.cpp`, `src/GPU2D_Soft.cpp` |
| P10 | Expand regular scanlines directly from 2D output with ARM64 NEON or a portable fallback. Capture keeps its unexpanded pixels | `src/GPU_Soft.cpp`, `src/GPU_Soft.h` |

The generated graphics cartridge in `rebit/scripts/host.sh` checks both framebuffers against bd17c371 in both CPU modes.
