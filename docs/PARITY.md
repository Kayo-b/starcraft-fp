# Trigger parity with StarCraft 1.16.1

The mission trigger engine (`src/fp_mission.h`) is written from the public scenario format documentation and OpenBW's code, never
from StarCraft's executable (see `openspec/config.yaml`). Whether it behaves like the real game is checked by playing the
same maps in both.

Each parity map (`src/fp_parity.h`) is a small self-checking mission over Bottleneck's terrain. Player 1 is you, player 8 a computer.
Its triggers set up one behaviour and end in **Victory** ("PASS: ...") when it holds, or in **Defeat** after 60 game seconds
("FAIL: ... (timeout)") when it does not. You only need to start each map and watch which screen comes up. Most finish in a few
seconds.

## Our engine

`make test` runs `fp_trigtest`, which plays every parity map headless and requires Victory.

## StarCraft 1.16.1 (by hand)

1. Write the maps into the 1.16.1 install (the files hold Blizzard terrain, so they stay local and are never committed):

       make build/parity_maps
       ./build/parity_maps ../starcraft-data/casc-scratch/extracted "$HOME/.wine/drive_c/GOG Games/Starcraft/Maps/(2)Bottleneck.scm"

   They go to `~/.wine/drive_c/GOG Games/Starcraft/Maps/fp-parity/` (a third argument picks another folder).
2. Start StarCraft 1.16.1 under Wine: `cd "$HOME/.wine/drive_c/GOG Games/Starcraft" && wine StarCraft.exe`.
3. Single Player, Expansion or Original, any name, then **Play Custom**. Open the `fp-parity` folder, pick a map, keep the game
   type **Use Map Settings**, and press OK.
4. Note the result: Victory or Defeat, and the PASS/FAIL line. Quit with F10 → End Mission → Quit Mission.
5. Fill in the table below, and the date.

A Defeat here, where our engine gives Victory, is a difference to fix in `fp_mission.h` (and its spec). Use the map's own
description and the trigger code in `fp_parity.h` to see what it tests.

## Results

| Map | Tests | Our engine | 1.16.1 | Date |
|-----|-------|-----------|--------|------|
| switch-order | a trigger sees a switch an earlier trigger set in the same pass | Victory | not checked | |
| computer | a computer player's trigger runs | Victory | not checked | |
| preserve | a trigger runs once; with Preserve Trigger it runs every time | Victory | not checked | |
| wait | Wait holds a trigger's next action until a later pass (ours: 48 frames for 2000 ms) | Victory | not checked | |
| elapsed | Elapsed Time counts game seconds of 15 frames | Victory | not checked | |
| countdown | the countdown timer counts down game seconds | Victory | not checked | |
| bring | Bring counts a player's units in a location | Victory | not checked | |
| command | Command counts a named player's units, and Foes' men | Victory | not checked | |
| create-order | Create Unit and Order: units made at A walk to B | Victory | not checked | |
| remove-not-death | Kill Unit counts as a death, Remove Unit does not | Victory | not checked | |
| kill-credit | a kill counts for the killer's player, a death for the victim's | Victory | not checked | |
| accumulate | Set Resources adds and Accumulate sees it | Victory | not checked | |
| opponents | Opponents counts the players still against you | Victory | not checked | |
| text-comment | Display Text, objectives and Comment run and the trigger goes on | Victory | not checked | |
| give | Give Units to Player hands a unit over | Victory | not checked | |
| move-unit | Move Unit puts a unit at another location | Victory | not checked | |
| most-least | Command the Most and Command the Least compare with the other players | Victory | not checked | |
| most-tie | a tie: Command the Most holds for nobody | Victory | not checked | |
| most-at | Commands the Most At counts only the location | Victory | not checked | |
| resources-most | Most and Least Resources after Set Resources | Victory | not checked | |
| score | Set Score, Score, Highest and Lowest Score (custom), and Total | Victory | not checked | |
| kills-score | a kill: Most Kills and the Kills score | Victory | not checked | |
| ai-suicide | Suic sends computer units to attack enemies | Victory | not checked | |
| ai-rescue | Rscu switches a computer player to Rescue Passive | Victory | not checked | |
| ai-bunker | EnBk sends infantry into the closest Bunker | Victory | not checked | |
| ai-transport | EnTr boards a transport and ExTr unloads it | Victory | not checked | |
| ai-patrol | StTg sets the target and StPt patrols units there | Victory | not checked | |
| ai-diplomacy | Ally and Enmy switch alliance for players with units in the location | Victory | not checked | |
| ai-junkyard | JYDg makes units wander out of their location | Victory | not checked | |
| ai-move-dt | MvTe moves Dark Templars to the location | Victory | not checked | |
| ai-nuke | NuHe orders a Ghost to launch a Nuclear Strike from a ready Silo | Victory | not checked | |
| ai-recall | ReHe orders an Arbiter to recall friendly units from the location | Victory | not checked | |

## Open questions the maps answer

- **elapsed**: whether Elapsed Time counts game seconds (our choice: 15 frames) or frames (OpenBW's own code).
- **remove-not-death**: whether Remove Unit leaves the death counts alone.
- **command**: our counting fixes what looks like an OpenBW slip (it counts the triggering player's units of a type).
- **wait**: StarCraft's wait step (ours, after OpenBW: 42 ms of game time per frame).
