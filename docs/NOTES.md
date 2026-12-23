# Notes on iw4sp.exe (Steam, 4,480,056 bytes, sha256 2f8c9cfda1b8c0fb...)

Addresses at image base 0x140000000, found by reading the program. **Not tried in the running game yet.**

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
