# MW2 Split-Screen

Local 2-player split-screen Special Ops with controllers for the PC version of Call of Duty: Modern Warfare 2 (2009),
64-bit Steam build (`iw4sp.exe`).

**Status: early test version.** See [CHANGELOG.md](CHANGELOG.md).
- SPLIT SCREEN in the game's own Special Ops menu, with a lobby for both players
- two halves, one above the other, side by side or "Classic" as on the consoles, each player with their own controller (with rumble), gun and HUD
- button pictures as on the consoles (inside the mod; pictures of your own in `<game>\glyphs\xbox` or `<game>\glyphs\ps3` are used instead when they are there)
- aim assist for controllers with the rules and numbers of the console version, for both players, without its swing onto an enemy when taking aim; it can be switched off
- all Special Ops missions can be chosen from the start
- played offline; nothing is sent to other players

A separate project from [mw3-splitscreen](https://github.com/niclolxd/mw3-splitscreen), with the same aim.

## Install

Download `mw2-splitscreen-setup` from the newest [release](https://github.com/niclolxd/mw2-splitscreen/releases) and run it: it finds the game through Steam, installs the mod and lets you choose: start with Play in Steam, with an icon of its own, or both. Windows may warn that it does
not know the program (it is not signed). There is also a zip to copy by hand. On Linux (SteamOS, Steam Deck, Steam Machine) run `bash mw2-splitscreen-linux-installer-VERSION.sh` in a terminal; everything is inside the file. SteamOS, controls and settings:
[packaging/README.txt](packaging/README.txt).

## How it works

- `src/launcher.cpp` (`mw2ss.exe`): starts `iw4sp.exe` and loads `mw2ss.dll`.
- `src/mw2ss.cpp` (`mw2ss.dll`): hooks the game. Player 2 is the second client of the game's own co-op mode, hosted locally with no
  network; the match frame is drawn once per player.
- `src/setup.cpp`: the setup program.
- `docs/NOTES.md`: what is known about the game's code.
- Build: `sh build.sh` (llvm-mingw), with test commands: `sh build.sh test`. Package: `sh tools/package.sh VERSION`.

This repository holds only original code and notes. It contains no game files: you need your own copy of Modern Warfare 2 on
Steam.

The mod stands on its own feet: [docs/PRINCIPLES.md](docs/PRINCIPLES.md).

## Bug reports

Please use the form under [Issues](https://github.com/niclolxd/mw2-splitscreen/issues/new/choose) and add the file `mw2ss.log` from the game folder.

## Contributions

This is a personal project and does not accept outside contributions (pull requests are not reviewed or merged).
