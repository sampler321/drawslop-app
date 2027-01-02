# Known problems

- **Heavy drawings are slow on old tablets.** Hundreds of wet or textured strokes take time to paint again after a change.
- **PDF and Illustrator exports of rough paint are large and slow.** Every bit of texture becomes a vector shape. Illustrator needs time to open them.
- **Live water spreads further than in other apps** on wide brushes.
- **Imported Photoshop and Procreate brushes come close, not exactly.** Settings without a match here are left out. Shapes and grains that belong to Procreate itself are not in its files; the nearest one here takes their place.
- **Android is new.** Its speed on real tablets is hardly tested. New versions are tried on a tablet played by a computer. Only 64-bit ARM.
- **Linux is new and experimental.** It was tried without a real pen and without a real graphics card; tell us how it goes. On a computer with two graphics cards the app takes the fast one; start it with `DRAWSLOP_GPU=desktop drawslop` to have the other. On X11 (Linux Mint, Xfce) a pen was only tried as a pretend one. If yours does odd things: start it with `DS_HEAR=1 drawslop` and send us what it writes. The on-screen keyboard is the one of your desktop; it was not tried on a real touch screen.
- **The Mac version is new and experimental.** It was tried on Macs in a data centre, by a script: no Wacom tablet, no hands on a trackpad, no real Intel Mac. It is not signed by Apple, so macOS asks you to allow it once.
- **Windows:** the installer is not signed, so Windows warns about it.
- **iPad:** new versions are tried in a simulator, not on a real iPad. The app is not in the App Store. It has to be signed with an Apple ID and, with a free one, renewed every seven days.
- No text, no layer groups inside groups, no layer masks, no PSD files.
- No screen reader support: the app draws its own buttons.
