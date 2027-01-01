# Fancy Pants Adventures – PS Vita port

**Work in progress.** A debug build exists, but it hasn't been run on a Vita yet.

An unofficial port of the Android game *Fancy Pants Adventures* 1.0.53. It loads the game's original ARM library (`libmain.so`) and replaces the Android parts it needs. This repository contains no game files; you need your own copy of the game.

## Building

You need CMake 3.21 or newer and the [softfp VitaSDK](https://github.com/vitasdk-softfp) in `~/vitasdk-softfp`.

```sh
cmake --preset debug
cmake --build --preset debug
```

This creates `build/debug/fancypants.vpk`.

## Running

On the Vita you need [kubridge](https://github.com/bythos14/kubridge) (`kubridge.skprx` under `*KERNEL` in `ur0:tai/config.txt`) and `libshacccg.suprx` in `ur0:data/`.

1. Create the game data from the merged APK (not the XAPK):

   ```sh
   scripts/prepare_data.sh path/to/Fancy_Pants_1.0.53.apk
   ```

2. Copy `gamedata/fancypants` to `ux0:data/`.
3. Install `fancypants.vpk` and start it.

The debug build writes its log to `ux0:data/fancypants/log.txt`, and vitaGL writes its errors to `ux0:data/vitaGL.log`. Crash dumps (`psp2core-*.psp2dmp`) end up in `ux0:data/`. The library is loaded at `0x98000000`, so subtract that from an address in a dump to find it in `libmain.so`.

With `-DPSVITAIP=<address>` set when configuring, the `send` target uploads a new build to a Vita running vitacompanion.

## Source

| Path | Contents |
|---|---|
| `source/main.c` | Startup: the fake NativeActivity |
| `source/java.c` | Stand-ins for the game's Java methods |
| `source/patch.c` | Patches to the game library |
| `source/dynlib.c` | Functions provided to the game library |
| `source/reimpl/sles.c` | Music playback through OpenSL ES |
| `source/reimpl/bionic.c` | Android libc functions that newlib lacks |
| `source/reimpl/`, `source/utils/` | The rest of the Android compatibility layer |
| `lib/` | Copies of FalsoJNI, FalsoNDK, so_util, vitaGL and others |

Based on [soloader-boilerplate](https://github.com/v-atamanenko/soloader-boilerplate).
