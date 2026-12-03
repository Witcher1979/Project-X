# Project-X (Special Edition '93) – native PC port

A native PC version of Team17's Amiga shoot-'em-up **Project-X Special Edition (1993)**, built from
**your own copy** of the game – the WHDLoad install `ProjectXSE_v1.5_0927.lha`.
No game code or data is included in this repository: everything the game needs is installed from your
archive on first run.

> **Status: work in progress.** The game boots, loads, plays its intro and title and runs level 1 in the
> headless test build. The Windows exe (launcher, settings, saves, gamepad) is not built yet – see *Roadmap*.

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

1. Check sound and the second fire button (weapon select).
2. Windows exe with the same front end as the Rainbow Islands port: self-installer from the `.lha`,
   launcher menu (resolution, picture, filters, frame rate, widescreen side fills, sound), gamepad,
   save anywhere in 10 slots, run-ahead, GPU shaders (sharp bilinear / CRT).
3. Built automatically by GitHub Actions; the exe contains no game data.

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
