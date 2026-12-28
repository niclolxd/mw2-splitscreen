MW2 SPLIT-SCREEN (Special Ops, 2 players on one screen)
=======================================================
For Call of Duty: Modern Warfare 2 (2009) on Steam, 64-bit single player / Special Ops (iw4sp.exe).
Early test version. Play OFFLINE: this old game has security holes in online play.

INSTALL
1. Easiest: run mw2-splitscreen-setup. It finds the game, installs everything and can uninstall it again.
   By hand (zip): copy mw2ss.exe and mw2ss.dll into the game folder (next to iw4sp.exe).
   Steam: right-click the game > Manage > Browse local files.
2. Start the game. The setup asks how you want to do that: Play in Steam, an icon of its own, or both. Run it again to change that.
   - Play in Steam: the setup puts the mod into the game's launch options (Steam closes for a moment). Launch options of your own stay.
   - Windows by hand: double-click mw2ss.exe (Steam must be running), or put this into the launch options, with your folder:
       "D:\...\mw2ss.exe" %command%
   - Steam Machine / Steam Deck / Linux: get mw2-splitscreen-linux-installer from the releases on GitHub and run it in a terminal in
     Desktop Mode: bash mw2-splitscreen-linux-installer-VERSION.sh   Everything is inside, nothing is downloaded. By hand the launch option is
       bash -c 'exec "${@/iw4sp.exe/mw2ss.exe}"' -- %command%
     In Steam Input use a gamepad layout for each controller.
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
If you set the launch option in Steam by hand, clear it, too: the game does not start with it any more. The setup does that for you.

Not made by or connected with Activision or Infinity Ward. No game files are included.
