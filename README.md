# Fancy Pants Adventures – PS Vita port

An unofficial port of the Android game *The Fancy Pants Adventures* (version 1.0.53) to the PS Vita. It loads the game's original ARM library (`libmain.so`) and replaces the parts of Android that it needs.

**This repository contains no game data.** You need your own copy of the Android game.

## What you need

On the Vita:

- Custom firmware and [VitaShell](https://github.com/TheOfficialFloW/VitaShell).
- **kubridge**: put [`kubridge.skprx`](https://github.com/bythos14/kubridge/releases) in `ur0:tai/`, add the line `ur0:tai/kubridge.skprx` under `*KERNEL` in `ur0:tai/config.txt`, then restart the Vita.
- **libshacccg.suprx** in `ur0:data/`. The [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) homebrew can set it up for you.
- About 165 MB free on `ux0:`.

On the computer:

- The game as a **single, merged APK** of about 175 MB, version 1.0.53. An XAPK won't work, and neither will one of the split APKs inside it.

## Installing

1. Create the game data, in one of two ways. Both check the game's version first.

   **With the release files** (Windows, Linux or macOS): you need [CMake](https://cmake.org/download/) 3.18 or newer and a build tool such as Make or Ninja, but not the VitaSDK. Put your APK in the same folder as the release's `CMakeLists.txt`, open a terminal there and run:

   ```sh
   cmake -B build
   cmake --build build
   ```

   The first command sets up the `build` folder, so it's needed the first time. The second creates the `fancypants` folder. If the APK is somewhere else, add its full path to the first command: `-DAPK=/path/to/game.apk`.

   **With this repository** (needs `bash` and `unzip`): don't use the commands above here, because this repository's own `CMakeLists.txt` builds the port instead. Run:

   ```sh
   scripts/prepare_data.sh path/to/game.apk
   ```

   This creates `gamedata/fancypants`.

2. Copy the `fancypants` folder to `ux0:data/` on the Vita, so that you have:

   ```
   ux0:data/fancypants/
   ├── libmain.so
   ├── assets/DataAndroid/
   │   ├── DataAndroid.pak
   │   ├── ExpansionFile.pak
   │   └── ...
   └── saves/
   ```

3. Copy `fancypants.vpk` to the Vita and install it with VitaShell. Accept the request for extended permissions; the port can't run without them.

To update, install the new VPK over the old one. Your progress is in `ux0:data/fancypants/saves/`, so back that folder up before you replace or delete anything there.

## Controls

The touchscreen works as it does on a phone. The Vita's buttons are passed to the game as a standard gamepad:

| Vita | Gamepad |
|---|---|
| Left and right sticks | Left and right sticks |
| D-pad | D-pad |
| Cross / Circle / Square / Triangle | A / B / X / Y |
| L / R | L1 / R1 |
| Rear touchpad, top left / top right | L2 / R2 |
| Start / Select | Start / Select |

## If something goes wrong

| Problem | What to do |
|---|---|
| "kubridge.skprx is not installed" | Check the line in `ur0:tai/config.txt`, then restart the Vita. |
| "libshacccg.suprx is not installed" | Put it in `ur0:data/`. |
| "you haven't installed the data files" or "Missing game data" | Check that the folders match step 2. |
| CMake says it found 0 or several `.apk` files | Leave one APK next to the release's `CMakeLists.txt`, or use `-DAPK=`. |
| CMake says the APK is incomplete | Use the merged APK, not an XAPK or a split APK. |
| CMake says it isn't version 1.0.53 | Use that exact version. Others won't work. |
| An old icon or LiveArea picture still shows | Back up your saves, delete the bubble and install the VPK again. |

After a crash, the Vita usually saves a file named `psp2core-....psp2dmp` in `ux0:data/`. Include it when you report the problem, and say what you pressed last.

## Building

You need CMake 3.21 or newer, Make, and the [softfp VitaSDK](https://github.com/vitasdk-softfp) in `~/vitasdk-softfp`. The regular VitaSDK won't work.

```sh
cmake --preset release
cmake --build --preset release
```

This creates `build/release/fancypants.vpk`. Use `debug` instead of `release` for a build that writes logs.

### Debugging

- The debug build writes its log to `ux0:data/fancypants/log.txt`, and vitaGL writes its errors to `ux0:data/vitaGL.log`.
- The game library is loaded at `0x98000000`. Subtract that from an address in a crash dump to find it in `libmain.so`.
- If you configure with `-DPSVITAIP=<address>`, the `send` target uploads the new build to a Vita that runs vitacompanion.

## Source

| Path | Contents |
|---|---|
| `source/main.c` | Startup: the fake NativeActivity |
| `source/java.c` | Stand-ins for the game's Java methods |
| `source/patch.c` | Patches to the game library |
| `source/dynlib.c` | Functions provided to the game library |
| `source/reimpl/music.c` | Ogg Vorbis decoding and looping for OpenSL ES |
| `source/reimpl/sles.c` | OpenSL ES: opening music, volume limiter and crash fixes |
| `source/reimpl/input_log.c` | Input and menu logging (debug builds only) |
| `source/reimpl/bionic.c` | Android libc functions that newlib lacks |
| `source/utils/glutil.c` | OpenGL startup, shaders, and keeping other threads out of it |
| `source/reimpl/`, `source/utils/` | The rest of the Android compatibility layer |
| `scripts/prepare_data.sh` | Creates the game data from the APK |
| `extras/livearea/` | Icon and LiveArea images |
| `lib/` | Copies of FalsoJNI, FalsoNDK, so_util, vitaGL and others |

## Credits

- *The Fancy Pants Adventures* was created by Brad Borne. All rights to the game, its name and its artwork belong to their owners. This project isn't affiliated with or endorsed by them.
- Based on [soloader-boilerplate](https://github.com/v-atamanenko/soloader-boilerplate) by Volodymyr Atamanenko, which builds on work by Andy Nguyen (TheFloW) and Rinnegatamante.
- Uses [vitaGL](https://github.com/Rinnegatamante/vitaGL), [FalsoJNI](https://github.com/v-atamanenko/FalsoJNI), FalsoNDK, so_util, [kubridge](https://github.com/bythos14/kubridge), libsndfile and the Vita port of OpenSL ES.

The port's own code is under the [MIT License](LICENSE). The libraries in `lib/` have their own licenses.
