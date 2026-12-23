# Notes on iw4sp.exe (Steam, 4,480,056 bytes, sha256 2f8c9cfda1b8c0fb...)

Addresses at image base 0x140000000, found by reading the program. Tried ones are marked.

## Frame and picture
| Address | What |
|---|---|
| 0x1400d5890 | the picture of a frame (menus, loading, match) |
| 0x1400bca00 | CG_DrawActiveFrame: builds player 1's camera, then calls 0x1400941b0 |
| 0x1400be710 | view values: field of view through 0x1400bc1e0 |
| 0x1400941b0 | hands the finished camera to the renderer |
| 0x1400ca4b0(refdef) | takes the next view number (0x140004a40) and renders: 0x140008210(refdef, view) |
| 0x14042d2f8 | player 1's refdef: +0x00 x, y, w, h; +0x10 tan x, tan y; +0x18 position; +0x24 axis (9 floats); +0x5c time |
| 0x1441136f0 | number of 3D views in this frame |
| 0x140422440 | player 1's playerState on the client |

Unlike MW3 there is no picture-in-picture camera, but the renderer counts its views, so a second call with player 2's camera
in the lower half is the way to try first.

## Co-op
| Address | What |
|---|---|
| 0x1400d23c0 | "coopConnect" to a host |
| 0x1400d25d0 | "coopLaunch" command |
| 0x14022d9e0.. | "coopAccept" sent to a client |
| 0x1400db470 | "nosplitscreen" (console leftover, picks the controller) |
| 0x140533cb8 | connection state (6: in the match) |

## Tried in the game
- The mod loads (`build/mw2ss.exe -game FOLDER`), the hooks at 0x1400d5b5f, 0x1400d58fa, 0x1400bcc6a and 0x140094257 work.
- `!views 2`: two views are built in one frame (0x1441136f0 counts to 2), then the drawing part crashes at 0x14005f4db with a
  bad pointer, also when 0x1400bca00 runs once per half and the renderer's frame (0x14000c840) begins only once.
- **With `sm_enable 0` (no shadows) two views work without a crash**: the lower half shows a full 3D view with its own camera
  and its own HUD (map, texts). The upper half stays black, only its HUD is there. The crash belongs to the shadow lists.
- **Two complete views, one above the other** (still `sm_enable 0`). What it took:
  - 0x14005c620 prepares only the last view: called for each (sites 0x14004539c, 0x1400456ee).
  - every view clears the whole picture: the second keeps the colours (clear 0x140051070, sites 0x14005ba12 and 0x14005c484).
- Open: with *different* cameras the upper half lacks part of the buildings and ground; probably the list of what is visible
  is kept once and overwritten by the second view. Then the shadows, then a real second player.
- **Both views are complete with different cameras, and shadows work** (`sm_enable 1`), tried in the Contingency snow mission:
  - batched world indices share one buffer that each view emptied (0x140005bb7): later views now add theirs behind.
  - one renderer frame has room for the lists of one view with shadows: the second gets its own memory, and the parts every
    view overwrites are kept and put back before it is drawn (`kViewParts`).
- **Two real players**: player 2 has their own soldier, camera, gun, scope and HUD; both see each other. What it took beyond
  the design: the list of models has to be emptied between the halves (0x140007b60; it held player 2's own body), and the
  buffers of batched indices are four times as large (two halves filled the game's own; its fallback then crashes on PC).
- Open: when player 2 aims, player 1's picture zooms, too; the HUD is squeezed to half its height; menus; player 2's pause.
- **Split screen from the game's own menu**: SPLIT SCREEN on the Special Ops menu, lobby on the mission's panel (difficulty,
  gunner role, both ready). Pause menu once over both halves, resume and restart work. Player 2 sees enemies where they are:
  skeletons are kept relative to the eye they were made for and must be made anew for the second half (0x1400d4a10).
- **All 25 so_* missions start, run and restart with two players** (tour of 2026-12-23, windowed 1080p). The arms of player 2's
  guns have to be set every picture (0x1400c5880); an error in player 2's half is cleaned up (`p2_put_back`).
- Builds: `sh build.sh` (normal), `sh build.sh test` (! commands, build/test).
- Room for two halves: the surface pool of moving models lies in own memory (37 places with its number: as it is, divided by 4, and
  cut to 16 bits as 0x2980), light places 3072 standing / 1024 moving while two play. `!limits` then reports nothing.
- End screen (coop_eog_summary) opens for player 1 over both halves; one update of the sounds per picture.

Vehicle camera: 0x14027f9e0 (called at 0x1400bed1c) smooths its angles and distance in 0x141b761a8, 0x38 bytes for each local client.
Both halves are local client 0, so the block belongs to the swapped regions (kOwn). The other small values that client functions keep outside
the client game (0x14052c190 step smoothing, 0x14052c6d0 free camera, 0x1403fdf50 characters on the compass) are set anew each call or the
same for both. Bullets from a snowmobile do not follow the camera for player 1 either.
