# Retro Launcher

A 3DS app (CIA) that scans the SD card for retro games, lists them with a system badge and a clean title, and starts
the one you pick in the matching RetroArch core.

Systems: Game Boy, Game Boy Color, Game Boy Advance, NES, Super Nintendo (including Super FX games), Genesis / Mega Drive,
Master System, Game Gear, Sega CD, Sega 32X, PlayStation, PC Engine.

## How it works

RetroArch on the 3DS runs every core as its own installed CIA and starts it with an application jump that carries the game
path. Retro Launcher does that same jump itself, so you skip RetroArch's menu. Cores are not bundled: they come from RetroArch.

| System | Core (RetroArch name) | Core unique id |
|---|---|---|
| GB, GBC | gambatte | 0xBAC01 |
| GBA | mgba | 0xBAC0E |
| NES | fceumm | 0xBAC03 |
| SNES | snes9x2010 | 0xBAC0D |
| Genesis, Master System, Game Gear, Sega CD | genesis_plus_gx | 0xBAC06 |
| 32X | picodrive | 0xBAC0C |
| PlayStation | pcsx_rearmed | 0xBAC15 |
| PC Engine | mednafen_pce_fast | 0xBAC14 |

The ids come from RetroArch's `pkg/ctr/Makefile.cores`. To use a different core for a system, create
`sd:/retrolauncher.ini` with lines such as `GBA=0xBAC02` (gpSP) and the launcher uses that core's id.

## One-time setup

1. Install the RetroArch **CIA** build (libretro nightly, `nintendo/3ds/latest/cia`) with FBI.
2. Install the core CIAs you need with FBI, or open RetroArch once and load a game with each core, which installs it.
3. Install `retrolauncher.cia` with FBI.
4. Put ROMs anywhere on the SD card. Disc games (PlayStation, Sega CD) need `.cue`, `.chd`, `.pbp` or `.iso`; a game in a
   folder whose name contains "Sega CD" or "MegaCD" is treated as Sega CD, any other disc is treated as PlayStation.
   BIOS files for those systems go in `sd:/retroarch/cores/system` as RetroArch expects.

## Use it

* **Up / Down** move, **L / R** (or Left / Right) jump a page, **A** or the on-screen **PLAY** button starts the game.
* **X** cycles the system filter (All, then each system that has games). **Y** scans again. **START** exits.
* The bottom screen warns if the core is not installed, or if the system needs a New 3DS.

## Notes

* SNES, Sega CD, 32X and PlayStation need a New 3DS to run at a playable speed, and some games will still struggle.
* Up to 800 games are listed. `.bin` files are ignored because they are ambiguous; use the `.cue`.
* Titles come from file names (text in brackets is removed), since these ROMs carry no icons.
* Not tested on a real console yet.
