# What to look for next

For whoever works on this, person or AI. The aim: find faults before a player does, and fix each one everywhere at once.

## How to go about it

1. **Say which kind it is.** *Universal*: in the engine or a shared script; fix it there, once, for all missions. *Per game*: the three mods (World at War, MW2, MW3) are separate
   programs; a fault found in one is likely in the other two, so check them the same day. *One scene*: a mission's own script; only then fix the mission.
2. **Search instead of waiting.** Nearly every fault so far was one of these:
   - a script uses `level.player`, `get_players()[0]` or entity 0 (distance, looking at, touching, rumble, who is the target)
   - the engine does something for local client 0 only, or keeps ONE value for both halves (a timer, a list, a fade, a sound channel): the second half uses it up or overwrites it
   - the game believes the second player sits at another computer and waits for a message from there, or sends one there
   - something is worked out from player 1's camera (sound, fog, shadows, effects, level of detail)
3. **Test the players apart.** Player 1 stays at the start, player 2 goes far ahead alone; then the other way round. Side by side nearly everything looks right.
4. **Measure before and after** with a line in the log of a test build, and count. "Sounds right" is not a result.
5. Write down what was not tried, here and in the changelog. Take a line out only when it was seen in play.

## Known open in MW2

- [ ] Crosshair green over the other player (`hook_look_trace`): from far away, beyond the gun's reach, and not through a wall
- [ ] Change the resolution in the options, then play for two: the pause menu of player 2 in the usual font. MW3 had a fault there; here the font is read from the game each time. `vid_restart` in the mailbox does nothing during a match
- [ ] A render size below that of the screen: in MW3 player 2's picture then began too far to the right in the classic view. Not looked at here
- [ ] The 19 corrected places in the scripts (`kBoth`): heard or seen in play only for the shouts; the rest (rumble in areas, drones, first rockets, areas that send enemies, bodies vanishing) only loads without errors
- [ ] Left as they are on purpose, look again: enemies who throw grenades switch to player 1, the sound of the room, call-outs of friends
- [ ] The Honey Badger's gun and engine seemed too quiet to a player. Measured: nothing lost, both players alike. Compare with the plain game
- [ ] The Honey Badger drives on only when both players are over the bridge and then in the area of a house: is it so in the plain game with two players?
- [ ] Radio to the end of every mission with much speech
- [ ] Player 1's half changed in the pause menu in the middle of a mission: drones, scopes, cameras, captions
- [ ] Campaign: the ice climb and the crawl at the end with a controller
- [ ] Steam Machine: this version

## The same list for every mission (tick per mission, players apart)

- [ ] Start, checkpoint, restart, both down, mission end, on to the next one: nothing left over (fog, messages, hints, sounds)
- [ ] Each player: every weapon kind, mounted guns, grenades, knife, picking up, swapping; bullet holes, shells, muzzle flash, sound of both
- [ ] Each player: hints and buttons of their own pad, objective markers, compass, stance, ammo, hit marks, damage arrows
- [ ] Enemies: shout, see, chase and shoot whichever player is near; areas that send enemies also react to player 2 alone
- [ ] Vehicles, companions, doors: do they wait for player 1 only?
- [ ] Rumble, shaking, slow motion, flash, blur, water, night vision: in the right half, and both when both are hit
- [ ] Radio and speech: every line once, none missing, the mission goes on after it
