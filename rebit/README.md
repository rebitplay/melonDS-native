# melonDS-native

The Nintendo DS core of Rebit's native app (`rebitplay/rebit-pocket`). The web cores are in `rebitplay/melonDS`; nothing of Emscripten or WebGL belongs here.

```bash
rebit/checks/api-boundary.sh          # pocket_core.h is plain C
rebit/checks/no-web.sh                # no files of the web cores
rebit/scripts/host.sh                 # build here and run the tests (needs Node)
rebit/scripts/android.sh arm64-v8a    # build with the NDK in rebit/scripts/ndk-version
rebit/scripts/ios.sh                  # Mac only, not run yet
```

Builds use 3 jobs; set `POCKET_JOBS` for another number. Apps include only `rebit/include/pocket_core.h` and pin a commit, from M2 on a tag `core-N`.

Branches: `main` is ours, `upstream` is a clean copy of melonDS. `master` and the other branches came with the fork and are not used. Changes over upstream are in `PATCHES.md`.

After cloning, so that neither can be pushed to by accident:

```bash
git remote add upstream https://github.com/melonDS-emu/melonDS.git
git remote set-url --push upstream DISABLED
git remote add rebit-web git@github.com:rebitplay/melonDS.git
git remote set-url --push rebit-web DISABLED
```
