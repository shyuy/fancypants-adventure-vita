# Fancy Pants Adventures for PS Vita

An unofficial port of the Android game *The Fancy Pants Adventures* (version 1.0.53) to the PS Vita. It runs the game's original Android code on the Vita and replaces the parts of Android that the game needs.

**No game files are included.** You need your own copy of the Android game.

| | |
|---|---|
| Title ID | `FPAD00001` |
| Port version | 01.00 |
| Game version needed | 1.0.53 (Android, `armeabi-v7a`) |
| Space needed on `ux0:` | about 165 MB |

## What's in this folder

| File | What it's for |
|---|---|
| `fancypants.vpk` | The port. Install it on the Vita. |
| `CMakeLists.txt` | Builds the game data folder from your APK. |
| `README.md` | This guide. |

## What you need

On the Vita:

- Custom firmware (HENkaku or h-encore with Ensō or similar) and [VitaShell](https://github.com/TheOfficialFloW/VitaShell).
- **kubridge**: put [`kubridge.skprx`](https://github.com/bythos14/kubridge/releases) in `ur0:tai/`, add the line `ur0:tai/kubridge.skprx` under `*KERNEL` in `ur0:tai/config.txt`, then restart the Vita.
- **libshacccg.suprx** in `ur0:data/`. If you don't have it, the [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) homebrew can set it up for you.

On the computer:

- [CMake](https://cmake.org/download/) 3.18 or newer, plus a build tool such as Make or Ninja. You don't need the VitaSDK.
- The game as a **single, merged APK** of about 175 MB. An XAPK won't work, and neither will one of the split APKs inside it.

## Installing

### 1. Build the game data

Put your APK in this folder, open a terminal here and run:

```sh
cmake -B build
cmake --build build
```

If the APK is somewhere else, use its full path:

```sh
cmake -B build -DAPK=/path/to/game.apk
cmake --build build
```

This checks that the game is the right version and creates a folder named `fancypants`.

### 2. Copy the data to the Vita

Copy the whole `fancypants` folder to `ux0:data/`, over USB or FTP with VitaShell. It should end up like this:

```
ux0:data/fancypants/
├── libmain.so
├── assets/
│   └── DataAndroid/
│       ├── DataAndroid.pak
│       ├── ExpansionFile.pak
│       ├── Musics/
│       └── ...
└── saves/
```

### 3. Install the port

Copy `fancypants.vpk` to the Vita, select it in VitaShell and press X. Accept the request for extended permissions; the port can't run without them.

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

## Updating

Install the new `fancypants.vpk` over the old one. You only need to copy the data folder again if a new version asks for it.

Your progress is in `ux0:data/fancypants/saves/`. Back that folder up before you delete or replace anything in `ux0:data/fancypants/`.

## If something goes wrong

| Problem | What to do |
|---|---|
| "kubridge.skprx is not installed" | Check the line in `ur0:tai/config.txt`, then restart the Vita. |
| "you haven't installed the data files" or "Missing game data" | Check that the folders match the layout in step 2. |
| The game closes or stays black at startup | Check that `libshacccg.suprx` is in `ur0:data/`. |
| The old icon or LiveArea picture still shows | Back up your saves, delete the bubble and install the VPK again. |
| CMake says it found 0 or several `.apk` files | Leave one APK in this folder, or use `-DAPK=`. |
| CMake says the APK is incomplete | Use the merged APK, not an XAPK or a split APK. |
| CMake says it isn't version 1.0.53 | Use that exact version. Others won't work. |

After a crash, the Vita usually saves a file named `psp2core-....psp2dmp` in `ux0:data/`. Include it when you report the problem, and say what you pressed last.

## Details

- The game is drawn at the Vita's full 960×544 resolution.
- The music is Ogg Vorbis, which the Vita's OpenSL ES library can't play, so the port decodes it.
- A limiter keeps the sound from distorting when many sounds play at once.

## Credits

- *The Fancy Pants Adventures* was created by Brad Borne. All rights to the game, its name and its artwork belong to their owners. This project isn't affiliated with or endorsed by them.
- Based on [soloader-boilerplate](https://github.com/v-atamanenko/soloader-boilerplate) by Volodymyr Atamanenko, which builds on work by Andy Nguyen (TheFloW) and Rinnegatamante.
- Uses [vitaGL](https://github.com/Rinnegatamante/vitaGL), [FalsoJNI](https://github.com/v-atamanenko/FalsoJNI), FalsoNDK, so_util, [kubridge](https://github.com/bythos14/kubridge), libsndfile and the Vita port of OpenSL ES.
- Built with the softfp version of [VitaSDK](https://vitasdk.org).

The port's own code is under the MIT License. The libraries above have their own licenses.
