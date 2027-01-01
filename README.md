<img src="assets/icon.svg" width="64" height="64" alt="">

# Drawslop

A vector drawing app for iPad, Android tablets, Windows, Mac and Linux that feels like a sketchbook. Every stroke stays an editable path: change its brush, texture, width or shape after you drew it. Watercolour flows between strokes, oil carries colour along its bristles, and all of it stays vector.

<a href="https://drawslop.pages.dev/film.mp4"><img src="assets/film.webp" width="720" alt="A few seconds of the Drawslop film: a sketch of a wave turns into an oil painting. Click to watch all of it."></a>

[Watch the film](https://drawslop.pages.dev/film.mp4) (two minutes, with music). Everything painted in it is painted by the app.

**This program is vibe coded.** Nearly all of the code was written by AI models, steered and tested by one person who draws. It has a lot of tests, but nobody has read every line. Keep copies of drawings you care about.

Downloads: <https://drawslop.pages.dev>. What does not work yet: [docs/KNOWN-PROBLEMS.md](docs/KNOWN-PROBLEMS.md).

## Open it on a Mac

Drawslop is not registered with Apple, so macOS stops it the first time. You only do this once:

1. Open `Drawslop-mac.dmg` and drag Drawslop to Applications.
2. Open it there. macOS says it was "Not Opened": click **Done**.
3. Open System Settings → Privacy & Security, scroll down to Drawslop, click **Open Anyway** and confirm.

**Why?** Registering costs $99 a year, and Drawslop is free, so we do not pay it.

**Is it safe?** The source is here and GitHub builds the released app from it, but you have to trust us and this download more than with a registered app:

- Apple has not scanned it for malware, and cannot block it later if something turns out to be wrong.
- macOS cannot tell who made it. If someone replaced the download with a harmful one, the warning would look the same. So only get it from <https://drawslop.pages.dev> or the releases here. `SHA256SUMS.txt` in each release shows whether a file is the one that was released.
- Updates inside the app are checked against a list on our website, not by Apple. Someone who took over the website could send you a harmful one.
- Like many Mac apps from outside the App Store, it is not sandboxed: it can reach most of what your account can.

**Open Anyway** is only for Drawslop. It does not turn off the protection of your Mac for other apps.

## Try it

1. Pick a brush (B), draw, and hold still at the end of a stroke to snap it to a clean shape.
2. Press V, tap a stroke, open Brush Studio and change its material. The stroke follows.
3. Select some shapes and press **Make brush**. Draw with them.

| Input | Action |
| --- | --- |
| B E P V A W G U C I T | Brush, eraser, pen, select, nodes, width, fill, shapes, cut, pick colour, trim |
| Two fingers | Pan, zoom, rotate |
| Two-, three-, four-finger tap | Undo, redo, hide the interface |
| Wheel, Space + drag | Zoom, pan |
| Two fingers on a touchpad (Mac, Linux) | Pan; pinch to zoom, turn to rotate |
| Two fingers on a touchpad (Android) | Scroll |
| Back button or swipe (Android) | Closes one thing at a time, then your drawings, then leaves |

Drawings save themselves to `Documents/Drawslop`. The app exports PNG, JPG, SVG, PDF and Illustrator files. It imports Illustrator and Photoshop brush files ([how](https://drawslop-docs.pages.dev/docs/photoshop-brushes)); no brush files of others come with it.

## Build it

The released versions are all built by GitHub, from the files in `.github/workflows/`. Those are also the best description of what each system needs; what follows is for your own computer.

All of it needs [Blood](https://github.com/anomalyco/blood) **0.0.22**, the language most of the app is written in. Its releases have ready compilers for macOS on Apple silicon and for Linux; its [website](https://blood-lang.org) tells how to install one. Newer versions may work, they were not tried.

**Tests**, on a Mac or Linux: `blood test`. They use a stand-in for the screen, `native/host_stub.c`.

**iPad**, on a Mac with Xcode:

```sh
native/ios/build.sh           # only compiles, unsigned
native/ios/build.sh ipa       # target/ios/Drawslop.ipa, to sign and sideload yourself
native/ios/build.sh sim       # for the iPad Simulator
native/ios/build.sh install   # signs with the Apple ID in Xcode and installs on the iPad on the cable
```

There is no team id in the project: the script takes the one Xcode knows, or say `TEAM=...`. Is `app.drawslop.ipad` taken for your Apple ID? Change it in `native/ios/Drawslop.xcodeproj/project.pbxproj` and in the last line of the script.

**Windows** needs two computers when you do it yourself. The Blood part is compiled on a Mac or Linux, with `clang`. The rest is compiled and linked on Windows 10 or 11 with the Visual Studio Build Tools, reached over ssh:

```sh
WIN=user@host ./build.sh
```

The folders of the Build Tools and the Windows SDK stand in `tools/env.bat`; change them to yours. The host makes a folder `drawslop` in the home folder there. `native/win/release.sh` makes the installer, and also needs NSIS and 7-Zip on the first computer. `.github/workflows/windows.yml` does the same without ssh.

**Android** (11 or newer, 64-bit ARM), on a Mac or Linux. Needs the Android SDK with NDK, platform 34 and build tools, a JDK, `glslang` and `spirv-cross`:

```sh
native/android/build.sh       # target/android/Drawslop.apk, signed with a key made on your computer
```

`native/android/release.sh` makes the public version and an F-Droid repository; the top of the script says what it needs. `UNSIGNED=1` leaves the signing to you, see `native/android/sign.sh`.

**Mac** (experimental, macOS 14 or newer, Apple and Intel processors; needs Xcode's command line tools):

```sh
native/mac/build.sh           # target/mac/Drawslop.app, and a .dmg and .zip of it
```

**Linux** (experimental, 64-bit Intel/AMD or ARM; Wayland or X11, needs OpenGL ES 3.2):

```sh
native/linux/build.sh         # target/linux/drawslop; the packages it needs are at the top of the script
```

Opening and saving elsewhere uses `zenity` or `kdialog`, so have one of them. `native/linux/package.sh` makes the AppImage and the archive; `.github/workflows/linux.yml` is how the released ones are made and tested.

## How it is made

- `src/`, in Blood: the document, ink, curves, the brush engine, tools, files, exports and the interface. It draws its own buttons.
- `native/shaders.hlsl.h`: what paint looks like, one source for all systems.
- `native/ios/`: Metal, Apple Pencil. `native/mac/`: the same renderer in a Mac window. `native/host_win.cpp` and `native/win/`: Direct3D 11. `native/android/`: the renderer of Windows on OpenGL ES. `native/linux/`: the renderer of Android in a Wayland or X11 window, first written by [cinderflaer](https://github.com/cinderflaer).
- The Mac can run the iPad host without a window. It plays a script of pen events and is used for tests; see the end of `native/ios/host_ios.mm`.

A stroke is a path with what the pen did. Paint is worked out from it by the graphics chip, at the size you look at, and can be thrown away at any time.

This repository is a copy of the source at the time of a release, without its earlier history.

## Licence

GPL-3.0-or-later, see [LICENSE](LICENSE). Parts of others: [THIRD-PARTY.md](THIRD-PARTY.md). Drawings and exports you make are yours.

Drawslop is not connected to Adobe, Procreate or any maker of brushes. Their names are only used to say which files it reads and what it was compared with.
