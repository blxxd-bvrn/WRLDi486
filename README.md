# WRLDi486

*For old computers (i486 ones) by THE WRLD.*

WRLDi486 is a graphical operating environment for 80486 PCs, written in
**Turbo C 2.01**. It runs on MS-DOS the same way Windows 3.1 did: it boots with
its own bitmap boot screen, then gives you a Windows 3.1 style desktop in VGA
640x480x16, with overlapping windows, an App Manager, and Windows-style and DOS
programs.

## Quick start

| File | Purpose |
|------|---------|
| `RUN.BAT` | Start WRLDi486 in DOSBox-X (fast) |
| `RUN486.BAT` | Start it at real 486DX2/66 speed |
| `BUILD.BAT` | Rebuild everything (`BUILD -Target wrld`, `-Target wolf`, `-Clean`) |
| `MAKEWRLD.BAT` | Rebuild from *inside* WRLDi486's MS-DOS Prompt (`D:\MAKEWRLD`) |

On a real 486 with MS-DOS 5+, a mouse driver and VGA: copy the contents of
`DISK\` to `C:\` and type `C:\WRLD` (or add `call C:\WRLD.BAT` to AUTOEXEC.BAT).

## What's inside

* **Shell / window manager** (`SRC\WM.C`, `GFX.C`, ...): VGA mode 12h with the exact Windows 3.1
  16-colour palette, banded off-screen compositing (nothing is drawn on the
  visible screen half-finished, so no flicker), thick sizing frames, captions, min/max/restore buttons,
  system menus, menu bars with mnemonics and accelerators, MDI child windows,
  minimised icons, outline moving and sizing, scroll bars, a software mouse cursor
  with 11 shapes, a blinking caret, double clicks, keyboard navigation (Alt, F10, Alt+F4, Alt+Space,
  Alt+Tab, Alt+Esc, Ctrl+Esc Task List, Ctrl+F4/F6), modal dialogs, the common File
  Open/Save dialog, font, colour and about boxes, a clipboard, colour schemes,
  desktop patterns, BMP wallpapers and screen savers.
* **Startup sound**: DISK\WRLD\SOUNDS\STARTUP.WAV (converted from ASSETS\STARTUP.MP3, 11 kHz 8-bit) plays in
  the background during boot through a Sound Blaster (DMA, settings from the BLASTER variable) or, without one,
  the PC speaker (PWM). Control Panel > Sound turns it on or off.
* **Bitmaps everywhere**: boot screen `BOOT.BMP` (converted from WRLD.BMP with an
  optimised 16-colour palette), 35 hand-made 32x32 icons in `DISK\WRLD\ICONS`, system bitmaps,
  wallpapers. Every icon, wallpaper and the boot screen is an ordinary BMP file you can edit with Paint.
* **Fonts**: System (VGA ROM, proportional), Fixedsys, Terminal, Helv (the custom
  thin `SANS.WFN`, designed for this project), Small Fonts, and the scalable stroked fonts
  Triplex, Sans Serif, Gothic and Script.
* **App Manager**: groups Main, Programs, Games, MS-DOS Apps; drag and drop, New/Copy/Move/Delete/Properties,
  Change Icon, Run.
* **Programs**: Notepad, Paint, Character Map, Control Panel (Color, Fonts, Ports,
  Mouse, Desktop, Keyboard, Date/Time, Sound, System), Clock, Calendar, File Manager,
  System Info, Task List.
* **Classic WRLD Music Maker**: pattern sequencer, piano-roll MIDI editor, song editor, General MIDI
  sounds (MPU-401), custom FM sounds with a sound designer (AdLib/Sound Blaster OPL2/OPL3), PC speaker
  fallback, MIDI file import/export and five sample songs in DISK\WRLD\MUSIC (see MUSIC.TXT).
* **Sound Recorder** (record/play/edit WAV with Insert, Mix, Delete, Volume, Speed, Echo, Reverse) and
  **Media Player** (WAV, MIDI and Music Maker songs). Digital audio streams to and from disk with
  double-buffered Sound Blaster DMA (DSP 1.x-4.x); Music Maker records vocal clips in sync with the song.
* **Games**: Solitaire, Minesweeper, Reversi, Hangman, and WRLDenstein 3D, a
  full-screen 256-colour raycaster in the style of Wolfenstein 3D (`SRC\WOLF`).
* **DOS programs** run full screen (MS-DOS Prompt, Turbo C 2.01 on D:, WRLDenstein 3D, anything you
  add). WRLDi486 saves the session, gives the program all conventional memory,
  and restores your windows afterwards.

## Building

`BUILD.BAT` runs `tools\build.ps1`. It starts a hidden DOSBox-X, compiles every changed `SRC\*.C`
with `TC\TCC.EXE` (large model, 80186 code), and links `DISK\WRLD\WRLD.EXE` with TLINK.
`tools\mkassets.ps1` regenerates every bitmap and font (`tools\assets.cs`,
`ASSETS\SANS.TXT`, `ASSETS\WRLD.BMP`). `tools\test.ps1` runs automation scripts
(`WRLD.EXE /SCRIPT=file`) headless and turns the screenshots they take into PNG files.
The API for writing applications is documented in `DOCS\APIGUIDE.md`.

## Folder layout

```
TC\            Turbo C 2.01 (compiler, libraries, IDE)
SRC\           WRLDi486 sources        SRC\WOLF\  WRLDenstein 3D   SRC\STUB\  app stubs
ASSETS\        source art (WRLD.BMP boot image, SANS.TXT font)
DISK\          the "C:" drive of the PC (WRLD\, GAMES\WOLF3D\, AUTOEXEC.BAT)
tools\         build/test scripts, asset generator, DOSBox-X
DOCS\          developer documentation
```

## Limitations (honest notes)

* WRLDi486 is a 16-bit real-mode environment running on DOS, like Windows 3.x's
  standard mode. Its "Windows applications" are WRLDi486's own built-in programs.
  It cannot execute real Microsoft Windows (NE format) executables; that would mean
  reimplementing the entire Win16 API.
* DOS programs run one at a time, full screen.
* About 600 KB of conventional memory is required. If EMS is available (EMM386, DOSBox-X), icons and the
  wallpaper are kept in expanded memory, which leaves about 140 KB free for documents.
