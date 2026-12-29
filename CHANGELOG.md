# Changes

## v0.4.2 (2026-12-28)

- Starting to aim no longer swings the view onto an enemy, with any gun, for both players: it felt like a jerk. Turning slower near an enemy, following one who moves past and the turn of the knife stay. Not tried in the game yet

## v0.4.1 (2026-12-28)

- The crosshair turns green over the other player, for both, as far as the gun reaches. The game itself does that for its own soldiers only. Seen in all three layouts, close up; not tried from far away or through a wall

## v0.4.0 (2026-12-28)

- **Turning with the stick and the aim assist follow the rules and numbers of the console game**, for both players (`src/aim.h`): slower turning while an enemy is near the crosshair and in the gun's range, the view following
  an enemy who moves past, swinging onto the nearest one when starting to aim, and the turn and the step of player 2's knife (player 1's is the game's own). Measured with simulated controllers.
  Not tried: with a real controller, behind a mounted gun, with a riot shield, two guns at once
- The D-pad stands in the middle of the arc at the ammo in every layout; it was a little to the left
- **Split-Screen in player 1's pause menu**: classic, left and right or top and bottom, and who has which side, seen at once. It has a line of its own below Quit; playing alone the menu is unchanged
- **All Special Ops missions can be chosen from the start.** Bravo, Charlie, Delta and Echo needed 4, 8, 20 and 40 stars; now none. Stars, best times and the saved progress stay as they are.
  Tried by locking the groups on purpose: the same presses that were refused then open all four; an Echo mission was started for two
- Side by side, both scopes were cut: the game draws the world only in a square in the middle of the whole screen while somebody aims through a scope, so each half lost its outer part. Each half has its own now (tried with a sniper rifle: either player alone and both at once; thermal scopes not tried)
- The setup asks how the game shall start with the mod: with Play in Steam (it sets the launch option itself, launch options of your own stay), with an icon of its own, or both; run again it changes that, and uninstalling takes it back.
  On Linux everything is inside the installer now, nothing is downloaded. Not tried: closing Steam from the setup on Windows, and starting the game from the new icon on Linux
- Player 1's half can be changed in player 2's pause menu as well (rows for the layout and the position)
- The figure that crouches or lies down no longer covers the D-pad: it stands left of it, above the name of the weapon
- The radio no longer falls silent for the whole mission after its first line: in Wardriving headquarters and Honey Badger speak again, and he answers when a target is marked by either player
- Enemies near player 2 alone shout and call out as well; the game only measured the distance to player 1
- More that only knew player 1 now counts for both (these load without errors, but have not each been tried in play): rumble and shaking of passing vehicles and explosions, helicopter missiles, bodies and helmets that vanish, enemies who keep coming only while a player is in their area, the first rockets that miss, the safe first seconds in the Gulag showers, whom the patrols in Contingency go for
- Buttons have the size they have on the consoles, measured in the fonts of the PS3 version. The round Xbox buttons are as large as the PlayStation ones
- The D-pad stands inside the arc at the ammo in every layout (one above the other it was far to the left of it), with the items as large and as close to it as on the console
- Classic view: ammo, arc, D-pad and "Press and hold .. for .." are as large and in the same place as in a video of the console
- The arrow of the mouse is above our lobby and settings, no longer below them; texts stand in the middle of the highlighted line
- Button pictures: after about three of them on the screen everything drawn later was missing, texts too (each was made of hundreds of small rectangles, and the game's list of things
  to draw was full). Each is one picture now
- The sticks and the D-pad in hints follow the pad of the player whose half it is, not always the first one
- The D-pad inside the arc at the ammo is the one of each player's own pad, instead of a grey cross
- The simple drawn buttons of older versions are gone; if a picture cannot be read, the name of the button stands there
- Tried with a test program: all 27 buttons in four sizes, an Xbox pad and a PlayStation pad for either player

## v0.3.1 (2026-12-25)

- **The buttons in hints, menus and labels are pictures, as on the consoles**: the mod carries a picture of every button, in an Xbox set and a
  PlayStation set, and draws the one that belongs to the controller in that player's hands (DualSense or DualShock 4: cross, circle, square, triangle,
  L1..R3; Xbox pads and the Steam Controller: A, B, X, Y, LB..RT). With two different pads each half follows its own.
- A picture of your own is used instead when it lies in `<game>\glyphs\xbox\...` or `<game>\glyphs\ps3\...` (same file names, PNG). None is needed:
  the mod works without that folder.

Not tried:
- The pictures were seen on screen in the WaW mod and measured in the MW3 one (a log of what each button reads); nobody has looked at MW2's hints
  with a pad in hand since the pictures went in


## v0.3.0 (2026-12-25)

- **Classic layout**, as on the consoles: two pictures set off against each other, the map of each player in the black corner beside their picture, the D-pad inside the arc at the right.
  In the lobby under PLAYER 1'S HALF: CLASSIC, TOP or CLASSIC, BOTTOM. Sizes and places were measured in a video of the console version.
- Tried with a test program in Armor Piercing, Overwatch, Evasion, Terminal and Sniper Fi; the other missions have not been looked at in this layout, and nobody has played with it yet.

## v0.2.1 (2026-12-25)

- Swapping the controllers in the lobby (Y): held, the button swapped them again and again. Now once for each press.

## v0.2.0 (2026-12-24)

- Side by side: in the lobby you choose where player 1's half is: top (as before), bottom, left or right. The choice is remembered.
- Controllers rumble: shots, wounds, going down, explosions nearby. On or off for each player in the pause menu. (PlayStation controllers
  read without Steam only by cable.)
  How strong it feels has not been tried by two players yet, nor has the swapping of controllers below: please report what is off.
- The end screen shows kills, headshots, accuracy, revives and times down of both players.
- The two controllers can trade places in the lobby (Y).
- The size of the HUD can be set in the pause menu.

## v0.1.8 (2026-12-24)

- Fixed: explosions close to both players could crash the game. Flying debris was still being worked out for player 1 while the picture
  of player 2 already changed it.
- The picture is clear while the field of view is changed; it was dark and blurred.
- An installer for Linux (SteamOS, Steam Deck, Steam Machine).

## v0.1.7 (2026-12-23)

- Big Brother: with player 2 at the gun of the helicopter, their view turns with it, as player 1's always did.
- While the field of view is changed, the pause menu goes away for a moment and both halves show what it looks like.
- The end screen shows player 2's own numbers in the missions that have them (races, The Pit, Body Count and others). The button beside
  "Play again", which did nothing, is gone.
- Player 2: no more extra click at the launch of a Predator missile, bullets whizz past their head, too, and hits on their riot shield
  shake and sound. The "take cover" text shows for them as well.
- Two controllers could be taken for one when both players pressed the same buttons at times; player 2's was then dead. Controllers that
  go off, even both at once, come back to the same player. Two PlayStation controllers are possible (tried with made-up ones only).
- The hints on the snowmobiles name the stick of the controller.
- Campaign with a controller: the ice climb and the crawl at the end wait for the mouse buttons; LT and RT do that now. (Not tried yet.)
- Menus: films and "click to continue" also go on with A, rows of the key settings no longer lose their keys, and the mission list stays
  usable when player 1's controller goes off.
- A changed resolution during a split-screen mission no longer ends it: apply it in the main menu.
- 4K: long texts and the button pictures have enough room. The letters at the right edge of the AC-130 picture end cleanly.
- The setup and the launcher are safer: complete files only, a message when the game is already running.

## v0.1.6 (2026-12-23)

- Where the game says "Press" (a door to breach) a tap is enough again; "hold" and reviving still need holding.
- The d-pad of the HUD is hidden in the AC-130 and at the gun of the helicopter.

## v0.1.5 (2026-12-23)

- Each player has their own field of view (65 to 90): in player 2's pause menu, and with LT and RT in player 1's.
- The AC-130 has a clear picture for both players; old pictures no longer smear player 1's.
- The countdown in the lobby could be skipped, and a mission could be broken off right at the start, both by chance.
- Player 2 has the same gun after reviving as before.
- Player 2 hears and feels the Predator missile speed up. The camera of the other player no longer shakes with it.
- With a controller the HUD shows a d-pad with what each direction brings, as on the consoles. The row of the PC game was cut off.
- With a controller, tapping reloads and holding revives or uses something. Next to a downed partner reloading was impossible.
- The Predator missile flies where player 2 looks. It flew a little beside the crosshair for the whole flight.
- The game works ahead for its server part while it draws. In player 2's half it then took player 1 for someone far away, ignored the
  steps and buttons of both players for up to seconds (they were pulled back, missiles did not obey) and dropped orders: no "Hold X to revive", no pistol when down, no music, red boxes
  that stayed after a Predator missile.
- When one player is down or dazed, the sound is no longer muffled for the other one as well.
- Menus show the button of the controller instead of "ESC", and the end screen says which buttons to press.
- Player 2's bullets go where the crosshair was when the trigger was pulled. The kick of the shot itself was added before, which sent
  every bullet of a Desert Eagle over the enemy's head.
- Shots of player 2 are no longer lost when the game hangs for a moment.
- A flashbang blinds player 2 as fully as player 1, and only their half.
- Pistols: quick shots count even when the trigger is not let all the way up. Some were lost before, for both players.
- Player 2 turns as slowly as player 1 with the zoom of the AC-130, on mounted guns, when stunned and when down.
- Player 2 sees the objectives while holding BACK (PlayStation: Create), like player 1.
- The mouse arrow hides in the menus when player 1 uses a controller; a thin black line divides the two halves.
- A PlayStation controller next to an Xbox one could drop out in the middle of a mission, because the mod took both for the same one.
- Closing a menu no longer makes player 2 crouch or jump. Their menu no longer jumps to "quit" when opened while walking.
- The pause menu no longer opens by itself in a solo mission after a round of split screen.
- The lobby works again after a mission that failed to load; rare crash while the game starts; garbled button pictures in 4K.
- The launcher checks all screens for the resolution and answers the questions about settings in every language.

## v0.1.4 (2026-12-23)

- Settings from another screen no longer start the game in 640x480: the launcher then takes the resolution of the desktop.
- "Set Optimal Settings?" is answered with No by itself; a controller cannot answer that window.

## v0.1.3 (2026-12-23)

- Player 2 has their own pause menu in the lower half, like in the MW3 mod: look sensitivity, invert, aim assist, restart, quit.
  It pauses the game for both players.
- The controller settings show only in the pause menu itself, no longer over the options and the question before quitting.

## v0.1.2 (2026-12-23)

- Snowmobiles: player 2 has their own camera. Before, their view turned with player 1's snowmobile.

## v0.1.1 (2026-12-23)

- Player 2 as the gunner of the AC-130 no longer sees player 1's picture shine through; a flashbang whitens their own half.
- Checked by tests: going down and reviving in both directions, winning a mission and its last screen, both roles in the two
  missions with a gunner.

## v0.1.0 (2026-12-23), first test version

- Special Ops missions for two players on one screen, offline: SPLIT SCREEN in the game's own Special Ops menu, with
  difficulty, the gunner role and "ready" for both players.
- Controllers for both players (Xbox style, PS5, PS4), with aim assist and the game's console turn rates.
- Player 2 has their own camera, gun, scope, minimap, ammo, damage effects and hints; both players see each other.
- One pause menu for both players; restart and quit work.
- Settings in `mw2ss.cfg`.
- Known: the soundtrack of a player who is down needs another listen; missions have been started, played into and restarted by
  tests, but hardly any has been played to its end by two people yet.
