# Project-X (Special Edition '93) – native PC port

A native PC version of Team17's Amiga shoot-'em-up **Project-X Special Edition (1993)**, built from
**your own copy** of the game – the WHDLoad install `ProjectXSE_v1.5_0927.lha`.
No game code or data is included in this repository: everything the game needs is installed from your
archive on first run.

> **Status: first playable Windows build.** `ProjectX.exe` installs the game from your archive and plays it
> with graphics, sound, keyboard and gamepad. Sound and the second fire button still need checking on real
> hardware – please report anything that looks or sounds wrong.

## Get the Windows exe

`ProjectX.exe` contains **no game code or data**. On first run it asks for your WHDLoad archive
(`ProjectXSE_v1.5_0927.lha`) – press Enter / A to choose it, or drag it onto the window or onto the exe.
The archive is checked (the right release, the installer present, the disk images intact), then the three
disk images and the installer's slave are unpacked into the install folder and the game starts.

Download it from this repository's **Actions** tab → latest *Build Windows exe* run → *Artifacts*
(`ProjectX.exe` + `SDL2.dll`).

4K screens are drawn at full resolution (per-monitor DPI aware).

Install folder (also settings, saves and the high-score file): `%APPDATA%\ProjectXNative\ProjectX\`.
Portable mode: a `data` folder with the installed files next to the exe is used instead.
`--reinstall` shows the setup screen again.

## Playing

| setting | choices |
|---|---|
| Display | window / fullscreen |
| Resolution | your monitor's modes plus common sizes up to 3840×2160 |
| Picture | original 4:3 / stretch to fill / integer scale |
| Filter | sharp / smooth / pixel art (Scale4x) / pixel art (Eagle) / CRT scanlines |
| GPU shader | off / sharp bilinear / CRT / CRT curved (OpenGL) |
| Frame rate | match monitor / 50 / 60 / 100 / 120 / 140 / 144 |
| Smooth motion | frame blend / off |
| Run-ahead | on (one frame less input lag) / off |
| Widescreen playfield | off / decorative border / extended scenery / blurred mirror |
| Weapon select | joystick + button 2 / button 2 only (the installer's CUSTOM2) |
| Sound | on / off |
| Trainers | off / on (the installer's CUSTOM1) |

| control | |
|---|---|
| arrows / WASD, d-pad, left stick | move |
| Space / Ctrl, pad A | fire |
| X / Alt, pad B or X | fire 2 (weapon select) |
| P | pause |
| Esc, pad Back | game menu: resume, save, load (10 slots), quit |
| F11 / Alt+Enter | fullscreen |
| Home | diagnostics overlay (frame rate, timing) |

The game runs at exactly 50 Hz like a PAL Amiga; the screen can refresh faster.

## How it works

Most Amiga ports either rewrite the game or need a full emulator such as WinUAE. This project sits in
between, the same way as the companion **Rainbow Islands** port:

- **A small Amiga machine in C** – 68000 CPU, chip RAM, copper, blitter, CIAs, Paula sound and a display
  renderer – just what the game uses, nothing more.
- **WHDLoad, re-implemented natively.** The WHDLoad installer for Project-X (by Psygore) contains a
  "slave": a small program that loads the game from the disk images and patches it to run from a hard
  disk. Here that slave runs **unchanged** inside the machine, and every call it makes into WHDLoad is
  answered in C (`src/whdload.c`):

  | WHDLoad function | what it does here |
  |---|---|
  | `DiskLoad` | reads from the installed disk images (`Disk.1` – `Disk.3`) |
  | `Patch` | applies the slave's patch lists (all of the installer's fixes) |
  | `Relocate` | loads the game's AmigaDOS executable into memory |
  | `Decrunch` | unpacks the game's `ATN!`-packed files (a C port of the game's own unpacker) |
  | `CRC16`, `Control` | version check, installer options (trainer off, cracktros skipped) |
  | `LoadFile`, `SaveFile`, `GetFileSize` | high-score file on your PC |

  So the installer's fixes – stable copper lists, removed access faults, the fixed second fire button,
  high scores saved to disk – all apply to this port too.

- **Memory map:** chip RAM `$000000-$07FFFF` (what the custom chips can see), the game's expansion memory
  at `$100000`, the slave at `$190000`, the WHDLoad function table at `$1F0000`.

## Display

The renderer draws one picture per frame covering the full overscan area at hi-res width (704 × 288,
lo-res columns `$71-$1D0`, lines `$1A-$139`; a lo-res pixel is two output pixels). Project-X's game screen
uses overscan (about 334 × 281 lo-res pixels), so a standard 320 × 256 window would cut off the score bar.

- lo-res and hi-res bitplanes, 1–6 planes, extra-half-brite, dual playfield, fine scrolling, modulos
- hardware sprites (DMA-driven and copper/CPU written), attached sprite pairs, playfield priorities
- interlaced screens (the Team17 logo) show the current field

## Verified so far

- Your archive's main program matches the release the installer expects (CRC16 `$B89E`).
- Every packed file unpacks to exactly its stated length with the packed data fully consumed.
- 12,000 frames (four minutes of game time) from power-on through the intro, title, level 1, a game
  over and a restart with scripted fire presses, without a crash.
- Speed: about 2,500 frames per second on one PC core (the game needs 50).

## Roadmap

1. Check high-score saving (written to `ProjectX.highs` in the install folder's `data` folder).
2. Feedback from playing the Windows build.

## Building and testing (developers)

The headless runner boots the game from the installed files and writes CPU state, RAM, rendered frames
and audio for checking:

```
gcc -O2 -Isrc src/amiga.c src/interp.c src/whdload.c src/saves.c src/platform.c src/install.c \
    src/smooth.c src/core_interp_only.c src/main_headless.c -lm -o px_headless
px_headless ProjectXSE.Slave DIR_WITH_DISKS out/run --frames 3000 --render out/frames --render-every 100
```

`DIR_WITH_DISKS` is the folder holding `Disk.1`, `Disk.2` and `Disk.3` from your archive.
Options: `--input FILE` (scripted joystick), `--wav FILE`, `--save-at N FILE` / `--load FILE` (machine
snapshots), `--custom N V` (installer CUSTOM options).

## Credits and legal

- *Project-X* © 1993 Team17. You need your own copy of the game; this project does not include or
  distribute any of it.
- The WHDLoad install (`ProjectXSE.Slave`) is by Psygore; WHDLoad by Bert Jahn. The slave is read from
  your archive at install time and is not included here.
- This port is an unofficial fan project and is not affiliated with Team17 or the WHDLoad authors.
