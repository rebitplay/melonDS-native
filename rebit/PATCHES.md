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

## Needed in M1

| # | What is wrong | Fix |
| --- | --- | --- |
| P1 | `DynamicLibrary_Load` in `rebit/emscripten/src/platform.cpp` always answers null, so the JIT's memory on Android falls back to `/dev/ashmem`, which Android 10 and later refuse. It builds, and probably crashes. Not tried on a phone | `dlopen` and `dlsym` |
| P2 | `md_load` wants two consoles or more | a mode with one |
| P3 | JIT or interpreter is chosen at build time | choose when loading |
| P4 | After 2 s without progress the frame barrier is dropped and the consoles may drift apart unnoticed | report it as a fault |
| P5 | `md_framebuffer` swaps the colours of every pixel on the CPU | hand out the screens, swap in the shader |
| P6 | Nothing says that the battery save changed | a counter |
| P7 | The log goes to stderr | a callback |

The runtime still lives in `rebit/emscripten`, although it builds natively: moving it to `rebit/core` waits for M1, which edits those files anyway.
