MW2 SPLIT-SCREEN (Special Ops, 2 players on one screen)
=======================================================
For Call of Duty: Modern Warfare 2 (2009) on Steam, 64-bit single player / Special Ops (iw4sp.exe).
Early test version. Play OFFLINE: this old game has security holes in online play.

INSTALL
1. Easiest: run mw2-splitscreen-setup. It finds the game, installs everything and can uninstall it again.
   By hand (zip): copy mw2ss.exe and mw2ss.dll into the game folder (next to iw4sp.exe).
   Steam: right-click the game > Manage > Browse local files.
2. Start the game with mw2ss.exe instead of the normal launcher.
   - Windows: the desktop shortcut, or double-click mw2ss.exe (Steam must be running).
   - Steam Machine / Steam Deck / Linux: get mw2-splitscreen-linux-installer.sh from the releases on GitHub, right-click it in
     Desktop Mode, make it executable under Properties > Permissions, and run it (or: bash mw2-splitscreen-linux-installer.sh).
     It finds the game, installs the mod and shows the launch option to set in Steam:
       bash -c 'exec "${@/iw4sp.exe/mw2ss.exe}"' -- %command%
     and in Steam Input use a gamepad layout for each controller. (Not tried yet.)
   Starting iw4sp.exe directly runs the game without the mod. Other mods in the folder are left alone.
   The question about "optimal settings" is answered with No by itself: your settings stay.

PLAY
1. Connect two controllers (Xbox style, PS5 or PS4). With only one, player 1 can use mouse and keyboard.
2. In the main menu open Special Ops and choose SPLIT SCREEN, under SOLO PLAY.
3. Choose a group and a mission. Both players are shown beside the list, with the difficulty and, for two missions, who
   is the gunner in the air.
   "Player 1's half" is where player 1 plays: top, bottom, left, right, or classic as on the consoles. Y (Triangle) swaps the two controllers.
4. Both players press ready. After a short countdown the mission starts: player 1 on the top half, player 2 on the
   bottom half.

CONTROLS (both players)
  Left stick  move              Right stick  look
  RT          fire              LT           aim down sights
  A           jump / stand up   B            crouch (hold: prone)
  X           tap: reload   hold: use, revive, pick up a weapon
  Y           next weapon       LB / RB      tactical / frag grenade
  L3          sprint, steady the scope       R3   melee
  D-pad       equipment         START        pause (for both players)

SETTINGS
mw2ss.cfg in the game folder (made the first time): sensitivity, inverted look, aim assist, field of view and rumble for each player, the size of
the HUD and the place of the halves. All of it can also be set in the pause menu (START) or the lobby. Open the file with a text editor while the game is closed.

FILES
  mw2ss.exe    launcher: starts the game and loads the mod
  mw2ss.dll    the split-screen mod
  mw2ss.cfg    settings, mw2ss.log  what happened (send this when something goes wrong)
Uninstall: run the setup again and choose Uninstall, or delete these files.
If you set the launch option in Steam, clear it, too: the game does not start with it any more.

Not made by or connected with Activision or Infinity Ward. No game files are included.
