# starcraft-fp — first-person view prototype over OpenBW

Status: **prototype v0.4**. First-person view over OpenBW state with Remastered HD terrain and sprites; playable FPS wave mode, RTS sandbox, 1v1 and replay viewer; the classic top-down view (V) in every mode.

## What it is / is not
- Rules and simulation come from OpenBW (a reimplementation of classic Brood War). They are *assumed* to match
  Remastered's rules; this is **not verified** (needs a Remastered-recorded replay with a known outcome).
- Not the Remastered client; no Battle.net compatibility. Game data is read from files you extract yourself from
  your own licensed install (`tools/extract_casc.cjs`; see the bw-casclib buffer-size caveat in that file's header).
- OpenBW and Titan Reactor licences are **unverified**; no code from either is copied here.

## Modes (`fp_play`)
    ./run.sh                          # watch the bundled demo replay from inside the world (starts at frame 6000)
    ./run.sh --fps                    # FPS wave mode on GAME_MAP, free movement: walk and shoot at the same time
    ./run.sh --fps --fps-order-move   # FPS wave mode with StarCraft move orders instead (the hero stands still to shoot)
    ./run.sh --campaign terran        # play the original StarCraft / Brood War campaigns in first person (--list-campaigns)
    ./run.sh --game MAP --mission     # a Use Map Settings map played in first person: its triggers, you as one hero
    ./run.sh --game MAP --skirmish    # your hero and base against the AI: the production director, three squads, the command menu
    ./run.sh --game MAP               # live RTS-style sandbox: possess a unit, give orders
    ./run.sh --host / --join HOST     # 1v1 over the network: a hero and a base each (see Multiplayer below)
    ./run.sh --inspect                # one Marine standing on GAME_MAP, the camera circling it (--inspect-unit ID: another unit)
    ./run.sh --gallery-core           # live 3-race showcase of the original-art + intentionally mod-adapted eye-level units
    ./studio.sh                       # launch StarCraft FP Studio (local web tool for maps, missions, triggers, sprites & assets)
    ./run.sh --replay FILE            # another replay;  --map FILE loads a map with neutral units only
    ./run.sh --topdown                # start in the top-down view (V switches between it and first person, in every mode)

`run.sh` builds `fp_play` when needed and passes `--data`. A `--game`/`--map` value that is not a file is looked up in your StarCraft
maps folder (`MAPS_DIR`), so `./run.sh --game "(2)The Small Divide"` works. `--fps` without `--game` plays `GAME_MAP`, and every `--fps`
run gets `--weapons "$WEAPONS_DIR"` when that directory exists (without it there is no gun art or sound). Extra arguments are passed through.

### FPS (`--game MAP --fps`)
You are Jim Raynor's Marine (`--race protoss`: Fenix's Dragoon, `--race zerg`: Hunter-Killer). Waves of the enemy race (`--enemy`,
default protoss) hunt you. The camera is locked to the hero; V or F step out of it to watch from above (the hero fights on its own
meanwhile; you can order it around there), F goes back into it.
- **Movement, free (the default)**: WASD drives the hero directly with velocity physics (acceleration, friction, wall slide) in any
  direction, with no orders, so you can walk and shoot at the same time. RMB sets an auto-walk goal at the crosshair floor point (any
  WASD input cancels it). Damage goes straight through OpenBW's weapon-hit resolution. Top speed 192 px/s at the default `--speed 90`,
  in proportion to it. The hero collides with buildings (any owner; mineral fields and geysers too) and with other players' ground
  units, sliding along them; your own units do not block it, and a hero standing in a unit's box can always walk out. The physics runs
  once per simulation frame in integers (1/256 px) and the input goes in as commands, so it also works in a multiplayer game; the
  camera is drawn between frames, ahead of the simulation by the input on its way (see Multiplayer). `--fps-move-shoot` is accepted
  as an alias.
- **Movement, order-driven (`--fps-order-move`)**: WASD issues short StarCraft move orders in the direction you face (pathing and
  collision are OpenBW's); RMB is a smart order at the crosshair (move to the floor point, or attack the unit). Shots are attack
  orders, so the hero stands still while firing at a target in range: a StarCraft unit cannot move and shoot at once.
- **Shooting**: mouse aims, hold LMB to fire at the enemy under the crosshair (small aim assist; no shooting through walls). The hero
  only fires while the trigger is held (StarCraft units normally auto-attack). Crosshair: green = enemy in weapon range, red = enemy
  out of range; firing out of range still shoots and always misses (with a bullet-impact sound from the mod).
- **Enemies**: melee units first (Zealots vs Protoss, Zerglings vs Zerg; 2 per wave, growing to 6), ranged ones
  (Dragoons, Hydralisks) join from wave 3 (up to 3). Against Terran it is the other way round: Marines from wave 1, Firebats join from wave 3. A wave spawns 420-760 px away, reachable and spread out, once the previous
  one is cleared and at least 8 s have passed. The AI is our own and simple (OpenBW has none): every enemy keeps attacking the hero.
- **Feedback**: a tracer for every shot (a miss falls short), a puff where a shot lands, a hit marker on the crosshair (red on a
  kill), a red mark at the view's edge toward whoever hit you, and red pulsing edges below 30% HP. All drawn from what the game
  shows, nothing sent as a command.
- **HUD**: wave, kills and enemies alive; HP bar; name/owner/HP of the unit under the crosshair; red flash when hit; a minimap
  (top left: terrain, unit dots, you and your view cone); a compass (bearing 0 = the map's top); H lists the controls (in every
  mode). R restarts (also after "YOU DIED"). `--fov DEG` (40..120, default 66) and `--sens X` (0.1..10, default 1) set the view
  width and the mouse rate.
- **Tuning** (percent of the StarCraft data, 10..1000): `--fire-rate N` and `--range N` (default 200 each), `--speed N` (movement
  speed, default 90; order-driven mode only).

### Missions (`--game MAP --mission`)
A Use Map Settings map (from StarEdit, SCMDraft or anywhere) played in first person. The map's own players, forces, units, locations,
strings and triggers are used: you take its first human slot, other human slots are closed, and computer players act through their
triggers and any `aiscript.bin` scripts those triggers start (and spec-ops behaviour otherwise). You play one hero: your unit standing in a location named `FP Hero`, else your first ground unit with a
ground weapon. A map that gives you none is refused. The FPS controls apply, and the fire-rate/range tuning applies to the hero's own
shots, not to the map's other units of its type. The fog of war is on.
- **Triggers**: our own engine (`src/fp_mission.h`), for every player in the game: StarCraft's loop (players 1-8 in order, every 31
  frames, waits, Preserve Trigger), every condition but Mission Briefing (the "most" and "least" ones compare you with every other player
  in the game, strictly: a tie holds for nobody; scores: Units and Buildings are OpenBW's build scores, Kills and Razings the destroy
  score of what you killed, Custom, and their sums), and every action but two (victory/defeat/draw, text, transmissions, objectives,
  switches, the countdown timer, create / kill / remove / move / order / give units, deaths, resources, scores, invincibility, hit points,
  energy, shields, hangar counts (Carriers, Reavers and Nuclear Silos), alliances, comments, all 34 trigger utility AI scripts
  (shared vision on/off `+Vi0`..`-Vi7`, `Suic`/`SuiR`, `Rscu`, `Enmy`/`Ally`, `MvTe`, `EnBk`, `EnTr`/`ExTr`, `StTg`/`StPt`,
  `JYDg`, `NuHe`, `HaHe`, `DWHe`, `ReHe`, `ClrC`, `VluA`), and the campaign and melee scripts in `scripts/aiscript.bin` (plus
  `scripts/bwscript.bin` when present, `src/fp_aiscript.h`: town building, training, upgrades, expansions and attack waves driving
  the production director and squads). Camera, sound, portrait, pause and leaderboard actions do nothing in first person.
  Not supported: Set Doodad State (OpenBW runs no traps or doors; a map holding a trap stops with an error, whatever its triggers)
  and unknown AI script ids. They are listed on the console when the map loads and skipped;
  such a condition is false.
- **HUD**: the mission's messages (8 s each, at most 6), its objectives (top right; O hides and shows them), the countdown timer, and
  MISSION COMPLETE / MISSION FAILED. Your hero dying fails the mission. R plays it again.
- **Directives** (`fp:` in a trigger's Comment action; StarEdit and StarCraft ignore comments, so the map stays valid in both):
  run when the trigger runs, for its player. `grant scan|drop|airstrike [N]`, `cooldown CALL SECONDS`, `fire_rate PERCENT`,
  `range PERCENT`, `damage PERCENT`, `heal`, `hunt LOCATION`, `hold LOCATION`; several per comment, separated by `;` or line breaks (`fp: grant scan 2; cooldown scan 5`).
  Unknown ones are reported on the console and skipped.
- **Support calls** (charges from directives, a cooldown each: scan 10 s, drop 20 s, airstrike 30 s by default): **1** a Comsat scan
  at the crosshair's floor point, **2** a supply drop (a Dropship flies in and heals your ground units within 128 px), **3** an
  airstrike (three Wraiths fly in, fight the enemies within 320 px of the point for 10 s, and leave). The support units are yours,
  invincible, and leave without counting as deaths; kills by them are yours. Every call is a command (recordings, a later co-op).
  **C** opens the command menu (see below) with the same calls as 1 / 2 / 3, each with its charges and cooldown; the call goes where
  the crosshair is when you pick it. The panel at the bottom right lists the charges and cooldowns.
- **Enemies** (computer players' armed ground units; there is no AI): each keeps a post and stays calm there until it notices you:
  you are within its sight range and not on higher ground, your shots are within 384 px, or you hit it. Then it alerts its player's
  units within 320 px (and they theirs), and they attack-move to where you were last seen. After 10 s without contact they walk back to
  their posts, and patrols resume. A cloaked hero that no detector of theirs sees is neither seen nor heard (its shots are silent);
  a unit it hits still notices, and the alarm goes to where it was. The HUD says DETECTED while an enemy has seen, heard or been hit by you in the last 3 s. Directives
  `fp: hunt LOCATION` (that player's units there always know where you are) and `fp: hold LOCATION` (they never leave their posts).
- **Bundled missions**: `build/missions DATA_DIR "(2)Bottleneck.scm"` writes `out/missions/fp outpost raid.scm` (the Ghost's
  spec-ops mission: cloak past the patrol onto the ridge, an airstrike there, destroy the Dominion outpost's relay turret (a detector:
  it sees through the cloak), then get to the evac point while the outpost hunts you), `fp raynor's raiders.scm` (Jim Raynor,
  the hero Marine with 200 HP and an 18-damage rifle, leads five Marines and a Medic: clear the Zerg at the crossing (an airstrike
  then), destroy their Hatchery while it sends hunting Zerglings every 40 s), and the same from the other races' side:
  `fp fenix's vanguard.scm` (Protoss: Fenix, the hero Zealot, with three Zealots and two Dragoons against a Zerg nest) and
  `fp hunter killer.scm` (Zerg: the hero Hydralisk, which burrows, with four Zerglings and two Hydralisks against a Terran outpost
  whose Missile Turret detects it)
  and `fp demo mission.scm` (two minutes, two Zerglings). `./run.sh --game "out/missions/fp outpost raid.scm" --mission`. They open
  in StarEdit too (a starting point for your own); they hold Bottleneck's terrain, so they stay local.
- **A squad** (raynor-squad): your units standing in a location named "FP Squad" when the mission starts follow you. **C 4**
  gives them orders at the crosshair: A follow me, B attack here, C move here, D hold. The HUD shows their number and order.
- **Kit**: **G** is the hero's ability. A Marine or Firebat uses Stim Packs if your player has researched them, or if it is a hero
  (Raynor) (10 HP; shots cool
  down in half the time and free movement runs half again as fast while it lasts). Directives set the hero's fire rate, range and
  damage, and heal it.
- **Zerg and Protoss heroes**: **G** burrows a Zerg hero that can (StarCraft's Burrowing: hidden from all but detectors, no
  moving or shooting underground; G again brings it up, also when pressed while it is still digging in). A Protoss hero's
  shields show as a blue band over the HP bar. G and Z work in every mode with a hero (missions, waves, skirmish, multiplayer).
  The support calls bring your race's units: Protoss an Observer over the point (15 s, a detector), a Shuttle (restores life
  and shields), Scouts; Zerg an Overlord over the point, an Overlord drop, Mutalisks. A mission keeps the races its map sets.
- **The Ghost** (a hero that is a Ghost, Kerrigan, Stukov or Duran): **G** cloaks and decloaks it with Personnel Cloaking,
  StarCraft's own (the research, heroes need none; 25 energy, then a drain while cloaked; only detectors see you). **Z** raises the
  sniper scope: the view zooms to a third of its field of view behind a scope mask (the mouse turns as finely), shots deal three
  times the damage at one and a half times the range and cool down twice as long, and you walk at half speed. The HUD shows the
  energy, CLOAKED and SCOPE.
- **Parity with 1.16.1**: `build/parity_maps DATA_DIR BASE_MAP [OUT_DIR]` writes 32 small self-checking maps on the base map's terrain
  (Victory when a trigger behaves as our engine says, Defeat on a timeout). By default they go into the 1.16.1 install's
  `Maps/fp-parity/`. `fp_trigtest` plays them headless (all
  Victory); playing them in the real game is by hand, see [`docs/PARITY.md`](docs/PARITY.md). They hold Blizzard terrain: local only.

### Campaigns (`--campaign NAME[:N]|MISSION`, `--list-campaigns`)
The original StarCraft and Brood War campaigns played in first person (`src/fp_campaign.h`), loaded directly from your local
install's `StarCraft.mpq`, `BroodWar.mpq` and `BrooDat.mpq` (`--install DIR`, or `SC_DIR` in `run.sh`; never committed).
- **Episodes**: `terran`, `zerg`, `protoss`, `bw-protoss`, `bw-terran`, `bw-zerg`. `--campaign terran` starts or resumes at the
  next unfinished playable mission; `--campaign terran:3` or `--campaign bw-terran05b` jumps straight to a mission;
  `--list-campaigns` prints all 64 missions and their completion status.
- **Hero and command layer**: the hero prefers a map's story hero, then a non-worker armed ground combat unit, else spawns a race
  hero near your base/start. Base-building missions automatically enable the production director, three squads and keyed command
  menu (`C`), with non-story heroes respawning at your base after 10 s; tactical no-base missions put your other starting combat
  units into `Alpha` following you. `OWNR` Rescue Passive slots run through the mission engine's rescue behaviour.
- **Progression**: completed missions are saved to `--progress FILE` (default `out/campaign_progress.txt`). On Victory, **N**
  advances to the next mission (`Set Next Scenario` when set, else the next playable mission in the episode).
- **Installation maps**: the four trap/door maps (`terran04`, `zerg05`, `protoss06`, `bw-terran07`) stay flagged `[skip]` and
  are skipped automatically because OpenBW runs no traps or doors; all other 60 original missions load and play.

### Production director (`--director`, `--produce LIST`; every race)
You say what you want and how many; the director builds whatever that needs (`src/fp_director.h`, your race's tech table in
`src/fp_techtree.h`, each checked against OpenBW's own rules by `fp_dirtest`). `--produce "siege_tank:4,marine:12:maintain,stim_packs"`
fills its list (names as in `fp_techtree.h`: units, buildings, research, upgrades with the level as the count). A batch entry leaves the
list once that many have started; a maintain entry replaces losses. List order is funding priority: an entry that could produce but lacks
the money holds back the ones below it. The director builds the tech path (producer, required buildings, the add-on on its building, a
Refinery when something costs gas), places buildings near the main base with a tile of room around them and away from the mineral line,
adds production buildings (up to three of a kind) when money piles up, trains SCVs (2.5 per mineral field, at most 60, plus 3 per Refinery),
staffs Refineries, keeps supply ahead, and expands on order (the HUD prompts it once the main base's minerals are 75% gone). It acts only
through your own commands, so it works in a multiplayer game too, and puts your selection back after acting. The panel at the top right
lists the entries and what each is doing. In the sandbox: `./run.sh --game "(2)Bottleneck" --produce siege_tank:2,siege_mode`.
Each race plays its own way. Protoss: Probes warp buildings in where a Pylon powers them (a Pylon first, another when there is no
powered room), Pylons for supply, Carriers and Reavers kept armed with Interceptors and Scarabs. Zerg: a Drone becomes the building
(on creep), larvae morph into units (shared with the Drones while the list waits for them), Overlords for supply, another Hatchery
when the larvae cannot keep up, Lair, Hive and Greater Spire morphed from their buildings, Lurkers from Hydralisks (Lurker Aspect first),
Guardians and Devourers from Mutalisks. Archons and Dark Archons (two units merging) are not offered.
`./run.sh --game "(2)Bottleneck" --race zerg --produce lurker`.

### Skirmish, squads and the command menu (`--game MAP --skirmish`)
Your hero next to a melee base (a town hall and four workers of your race, `--race R`), with the production director running for you,
as in a multiplayer game, against the AI (`src/fp_ai.h`; its race is `--enemy R`, Terran when not given): its own director and squads,
a build that grows in steps (Terran: Marines; at 3 minutes an Academy, Stim Packs, Medics and Firebats; at 7 Siege Tanks and Siege Mode;
at 9 upgrades. Protoss: Zealots; Dragoons and Singularity Charge; Reavers and an Observer; upgrades. Zerg: Zerglings; Hydralisks and
Metabolic Boost; Lurkers; upgrades), attack waves on your base once its Alpha squad is big enough, and its hero going with them. `--ai easy|normal|hard`: the first wave no earlier than 8 / 6 / 4 minutes, then every 4 / 3 / 2, of 6 / 8 / 12
units. You play the hero and command through the **command menu** (below):
- **Squads**: Escort (follows you), Alpha and Bravo (attack here, move here, hold, follow me, defend the base; Bravo starts defending the
  base), and "new units join ..." for each. Units made for the list join the squad that was chosen; other combat units join Bravo. Orders
  go out as your own commands, to every member in selections of up to 12.
- **Produce**: every combat unit of your race, then how many (1-9, 0 for 10; Shift with the number keeps that many: "maintain"), or
  "remove the last entry". **Research** and **Upgrades**: every research of your race, and the next level of every upgrade (one
  researched or listed, or an upgrade's last level, is grey and refused). **Build**: your race's defences (Bunker or Missile Turret;
  Photon Cannon or Shield Battery, which get a Pylon beside them if the spot is unpowered; Sunken or Spore Colony, a Creep Colony on
  creep that then morphs): its footprint follows the crosshair (green: it can go there), LMB places it (the director builds what it
  needs first, then a worker builds it there), RMB cancels. **Expand**: the director takes the nearest free base with your town hall.

### The command menu (C)
**C** opens it beside the minimap; the mouse keeps aiming and LMB keeps firing while it is open, and a walk key you already hold keeps
walking. The first page is numbered: 1 Produce, 2 Research, 3 Upgrades, 4 Squads, 5 Build, 6 Expand (and 7 Support when the game has
support calls); in a mission it is the support calls themselves (1 scan, 2 drop, 3 airstrike). The pages below are lettered (A Marine,
B Firebat, ...; A Zealot or A Zergling for the other races). Each entry shows its key, the game's own command icon (yellow: can be done; grey: not now), its name and its cost or
charges. An order aimed at a spot (attack here, move here, a support call) goes where the crosshair is when you press its key; aimed off
the floor it is refused and the menu stays open. Backspace or RMB goes back a page (or out of "how many"), Esc closes it, and so does C on
the first page. Examples: C 1 A 6 = six Marines; C 1 C Shift+4 = keep four Medics; C 4 B A = Alpha attacks at the crosshair; C 5 A =
place a Bunker. The icons need two more files from your install in the data directory (230 KB, local only):
`node tools/casc_get.cjs "<StarCraft install>" "$DATA_DIR" '^(unit\\cmdicons\\cmdicons\.grp|game\\ticon\.pcx)$'`; without them the
menu is text only.

### Multiplayer 1v1 (`--game MAP --host [PORT]` / `--game MAP --join HOST[:PORT]`)
Two players over TCP, each on their own computer (or two windows on one). StarCraft melee start: each player gets a town hall,
4 workers and 50 minerals, plus their race's FPS hero next to it (Raynor's Marine, Fenix's Dragoon, the Hunter-Killer). Both
games run the whole simulation in lockstep (OpenBW's `sync.h`, `src/fp_net.h`); only commands travel, and a command takes effect
in both games on the same frame, a few frames (the latency) after it was given. The host measures the round trip in the lobby and
picks the latency from it (localhost and LAN: 2 frames, 83 ms; a 100 ms round trip: 3; 200 ms: 4), and the joiner takes it.

    ./run.sh --host                   # wait for the other player on port 6112 (GAME_MAP, or --game MAP; --race R)
    ./run.sh --join 192.168.1.20      # on the other computer: the same map file, --fire-rate/--range/--speed/--fps-move-shoot

- **Commanding** (on by default; `--no-director` turns it off): each player has the production director, the three squads and the
  command menu (C), as in a skirmish, in their own race (Terran is the default; `--race protoss|zerg`).
- **Hero view** (the start): the FPS controls (WASD order-driven movement, hold LMB to fire, RMB move/attack at the crosshair).
  A dead hero comes back at its start location after 10 s. The top line counts hero kills : deaths.
- **Free movement** (`--fps-move-shoot`, both players): walk and shoot at once. Walking input and shots are commands like any other,
  so they land a latency later; your own camera does not wait for that: it runs the same movement code ahead over the input
  still on its way, which is exactly where your hero ends up (only terrain stops a hero), and draws in between frames.
- **Smooth motion**: the simulation moves units 24 times a second; every unit (the other player's hero, your base, the follow
  camera in the order-driven hero view) is drawn on its way between the last two simulation frames, at most a frame (42 ms) behind.
- **Commanding the base**: F steps out of the hero to command the base from above (the top-down view: LMB select or drag a box,
  RMB order, T worker, Y combat unit, B supply at the mouse, X stop, E into the selected unit, the minimap); V switches that to the
  first-person free camera with the game sandbox controls (LMB select, RMB order, E possess, ...). Meanwhile the hero fights like any
  StarCraft unit. F, or E with the hero selected in first person, goes back into it.
- Victory and defeat follow StarCraft's melee rules (a player who loses every building is defeated). Q leaves the game (the other
  player wins and their game goes on). Pause, sim speed and restart are off.
- Fog of war, as StarCraft draws it for you: the other player's units are drawn, and can be targeted, only where your units see
  them (neutral units always). The terrain, and what stands on it, is drawn at full brightness where you see, dimmed where you have
  seen before, darker where you never have; OpenBW refreshes vision every ~4 s, and the change fades in a quarter second. An enemy
  building you have seen stays drawn, dimmed, where you saw it (not a target) until that spot is in sight again, even if it was
  destroyed meanwhile. Cloaked units: an enemy's, undetected, is a shimmer you cannot target (burrowed ones are not drawn at all);
  detected (a Missile Turret, Photon Cannon or Spore Colony near it, or an Observer, Science Vessel or Overlord), and your own, are
  drawn see-through. Free-movement shots at an undetected unit do nothing.
- Options: `--race R`, `--name NAME` (default `$USER`), `--latency N|auto` on the host (1..8 frames; default auto, from the round
  trip; a joiner's is ignored). The host waits for a player as long as it takes; a joiner retries for a minute.
- HUD, top right: the latency and the ping, the round trip during the game. The ping includes the wait until each game next reads the
  network (once per rendered frame), so it is higher than the network's own, ~30-70 ms with two windows on one computer: that wait
  is part of what the latency has to cover. The latency is picked for windows rendering at 60 Hz or more.
- Checked at the start: the program version, the map file (CRC), the latency, the FPS tuning and the movement mode must match. Every frame each game sends
  a hash of its state and the other compares it with its own: a difference stops the game with "out of sync at frame N" (none
  seen in the tests). "Waiting for NAME..." shows when the game has stood still for 0.3 s, or spent 40% of the last second
  waiting for the other one (a game that keeps stopping), and stays for a second after (it does not blink); "NAME left the game" or
  "Lost the connection to NAME" when the other game is gone.
- Not yet: more than two players (`sync.h` takes one peer), our own relay or NAT traversal (see "Over the internet"), rejoining a
  game after a dropped connection (a short Wi-Fi hiccup is fine: TCP resends, and OpenBW waits 60 s for the other game). Nothing in
  the game's controls makes cloaked or burrowed units yet (no tech or spell commands).

#### Over the internet
The joiner must reach the host's TCP port (6112, or `--host PORT`). Two ways, neither needs anything from this program (not tried
over the internet yet):
- **A virtual private network** (easiest): both install [Tailscale](https://tailscale.com) (or ZeroTier) and join the same network
  (Tailscale: the same account, or the host shares their machine with the joiner). The host runs `./run.sh --host`; the joiner
  `./run.sh --join 100.x.y.z`, the host's network address (`tailscale ip -4` on the host). Traffic goes straight between the two
  computers when the routers allow it, through the service's relays otherwise; either way the host's lobby measures the round
  trip and picks the latency (the status line says which).
- **Port forwarding**: the host's router forwards TCP 6112 to the host's computer; the joiner uses the host's public address. It
  does not work behind carrier-grade NAT (some mobile and fibre providers), and it shows the joiner the host's address.
Either way the host's firewall must let TCP 6112 in, both players need the same map file and the same version of this program
(both checked at the start).

#### Recordings
Every two-player game is recorded into `replays/<date>_<time>_<you>-vs-<them>.fpr` (`--record FILE` names it, `--no-record` skips
it; `--record FILE` also records a single-player game). Watch one with `./run.sh --watch replays/FILE.fpr`: 1 / 2 see the game
through a player's eyes (following their hero, with their fog of war), 0 all of it with a free camera; TAB, F, P, `=`/`-` and R as
in a replay. A recording holds the setup the lobby left (map, slots, random seed, FPS settings), every command of both players on
the frame it took effect, and the state hash after every frame: playback runs the same game and stops with a message where its
state differs (none seen in the tests). About 13 bytes a frame (~400 KB for 20 minutes). It needs the map file it was made on
(checked; `--game MAP` if it has moved) and the same version of this program. The single-player `--selftest-input` changes its game
outside the command stream (it spawns enemies), so a recording of it does not play back.

### StarCraft FP Studio (`./studio.sh`)
A local browser-based development tool (`tools/studio/`, `tools/fp_studio_cli.cpp`, running on `http://127.0.0.1:7749`) for creating and modifying scenarios, missions, and eye-level sprites:
- **Level & Terrain Editor**: open any stock `.scm`/`.scx` map (saved safely into `out/missions/`) or create a new blank map from scratch on any of the 8 StarCraft tilesets (64×64..192×192), paint megatile terrain (`MTXM`/`TILE` brushes categorized by ground elevation, cliffs, ramps, doodads, and water/lava), overlay the OpenBW walkability/heightmap, place/drag units, buildings, and named locations (`FP Hero`, `FP Squad`, patrol/evac zones) with optional `MapProbe` snapping, and drop an **FP Camera Pin** to render live 3D first-person previews via `fp_view`.
- **Mission & Trigger Editor**: configure players, forces, and starting researched techs; build StarCraft triggers (all 23 conditions and 57 actions supported by `fp_mission.h`) with a dedicated **`fp:` directive builder** (`grant`, `cooldown`, `fire_rate`, `range`, `damage`, `heal`, `hunt`, `hold`) and live OpenBW validation; start from ready-to-play templates (`Blank`, `Spec-Ops Ghost Raid`, `Squad Assault`).
- **Assets & Sprites Workshop**: browse all 3 races' units and buildings with provenance badges (`BW Eye-Level`, `Mod Adapted`, `SC2 Mod Exp`, `Top-Down Only`, `3D Model`), spin an interactive 17-direction turntable across animation poses and layers (`diffuse`, `teamcolor`, `ao_depth`, `normal`), run `eyelevel_anim.py` / `anim_tidy.py` / `relief_check.py` with live streaming logs and version rollback (`../starcraft-data/eyelevel-versions/`), render 4-angle in-game previews, and edit individual frames/team masks losslessly via `anim_frames.py` (preserving untouched 4×4 DXT blocks byte-for-byte, with Aseprite folder round-trip).
- **Playtest & Diagnostics**: one-click launch of the active map in `fp_play` (`--mission`, `--game`, `--skirmish`), `--inspect-unit`, or `--gallery-core`.

### Inspect (`--game MAP --inspect`)
One unit (a Marine; `--inspect-unit ID` for another units.dat id) stands on your start location on a bare map, and the camera circles
it so you can see it from every side: for looking at its art (L switches the eye-level sprites on and off, M the 3D models).
Mouse or A/D turn around it, W/S or the wheel move closer or farther (Shift faster), Space stops or restarts the circling, Up/Down raise
or lower the eye (above 18 degrees looking down the original art comes back). No crosshair, marks or orders. The top line shows the
distance, the eye height, how steeply you look down and which art is drawn. R puts the unit back. The unit faces south, and
a turret (the Siege Tank's, `--inspect-unit 5`; the Goliath's, 3) faces south with it. The ids are units.dat's (0 Marine,
32 Firebat, 37 Zergling, 66 Dragoon, 103 Lurker).

### Replay and game sandbox
- **Replay** (`--replay FILE [--start-frame N]`): watch from inside the world; no orders.
- **Game sandbox** (`--game MAP`): you are one player, a second base sits idle (OpenBW has no AI). You start possessing a worker.
  LMB select (Shift adds), RMB smart order (move/attack/gather/rally), E possess/release the selected unit (WASD then drives it with
  move orders), T train worker, Y train combat unit, B build supply at the crosshair (Terran/Protoss workers only), X stop.

### Top-down view (V, or `--topdown` to start there)
The classic StarCraft camera over the same game, in every mode: replays, recordings, the sandbox, and with a hero (F or V step out
of it to command from above; it fights on its own meanwhile). Drawn from the Remastered HD art the first-person view uses, as
StarCraft draws it: the map's terrain tiles, creep with its edges, and every image of every sprite (units with their shadows,
turrets and overlays, bullets, explosions, remnants) in StarCraft's order (by elevation, then north to south). It shows exactly what
the first-person view shows: units drawn between simulation frames, and in a two-player game or a player's view of a recording that
player's fog of war (the ground dimmed, the other player's units only where yours see them, buildings remembered, cloaked units as a
shimmer). 1280x800 by default (twice `--res`: the HD art has 4 texels per map pixel); about 2.5 ms a frame on 12 cores.
- **Camera**: WASD, the arrow keys or the mouse at the window's edge scroll (Shift: faster); the wheel zooms (1, 1.5, 2, 3 or 4
  screen pixels per map pixel; StarCraft draws 1); MMB drags the map; the minimap (bottom left: terrain, units, the view) moves it
  on a click or drag. TAB follows the next unit; scrolling or F lets go.
- **Commands** (sandbox, commanding your base): LMB selects the unit under the mouse (Shift adds), a dragged box selects your units
  in it (units before buildings, 12 at most); RMB orders the selection to the unit or ground under the mouse (also on the minimap);
  T, Y, X as in first person; B builds a supply structure at the mouse; E goes into the selected unit in first person.
- **Replays and recordings**: a click on a unit follows it.
- V switches back to first person (with a hero: commanding from the first-person free camera; F goes back into the hero).
- Creep edges need `TileSet/<tileset>.dds.grp` in the data directory (see External assets); without it creep has straight edges.

### Common controls and options
- Mouse look (about 64 degrees up and down, enough to aim down a cliff or up at its edge); WASD moves the free camera (Shift = 3x speed); F free camera; TAB follow the next unit; V top-down view; L eye-level sprites on/off; M cycle 3D models; P pause; `=`/`-` sim speed
  (x0.125..x16); R restart; ESC release/capture the mouse; F12 screenshot (`fp_shot_NNN.ppm` in the working directory); Q quit.
- `--race R` / `--enemy R` (terran, protoss, zerg; default terran vs protoss), `--res WxH` render resolution (default 640x400),
  `--window WxH` (default 1280x800), `--fullscreen`, `--sim-speed X` starting sim speed (0.125..16), `--no-capture` leaves your
  pointer alone, `--no-vsync` turns off the 60 Hz vsync cap (soft-capped at 240 fps; the software renderer runs at ~2-3.5 ms/frame). `--view-dist PX`, `--eye PX`, `--level-h PX` (see
  Rendering model).

## External assets and licences (nothing below is in this repo)
- **StarCraft data**: extracted by you from your own install (`tools/casc_get.cjs`; `bw-casclib` has a buffer-size bug, see the script header).
  The top-down view's creep edges are 8 more files (2 MB): `node tools/casc_get.cjs "<StarCraft install>" "$DATA_DIR" '^TileSet\\[A-Za-z]+\.dds\.grp$'`
  (with `bw-casclib` reachable through `NODE_PATH`).
- **Gun art and sounds** (`--weapons`): a local copy of the GZDoom mod "Boltgun Doom" (credits: Ultra.Boi; based on *Warhammer 40,000: Boltgun* by
  Auroch Digital). No licence file ships with it and it is third-party/Games Workshop IP: keep it local, do not commit or redistribute it. The code
  reads `Patches/BLTR{G,F}*.png` and `Sounds/Weapons/Boltgun`, `Sounds/Player/{Pain,Death}` from that directory only.
- OpenBW and Titan Reactor licences are unverified; no code from either is copied here.
- System libraries: SDL2, SDL2_ttf, libpng, libvorbisfile (all already installed here; none were installed by this project).

## Tests
`make test DATA_DIR=... MAP=".../(2)Bottleneck.scm" MOD_DIR=.../W40K_Boltgun_Doom_a0.9.1` runs the headless suites: `fp_terraintest` (the terrain
model against OpenBW's walkability and ground heights; `TERRAIN_MAPS=...` adds maps), `fp_gametest` (RTS orders, determinism, a damaged recording refused),
`fp_fpstest` (arena, waves, enemy AI, fire/trigger/range, death, units drawn between frames, the hero's sight following it into the fog, who is a target: every non-allied player's units, a flyer only with an air weapon; the Ghost's cloak and scope; a Zerg hero's burrow), `fp_fogtest` (the fog of war drawn
for one player: terrain brightness and its fade, a building remembered and forgotten, cloaked and burrowed units, detection,
the cost per frame; a third argument writes its frames as PPMs), `fp_topdowntest` (the top-down view on a Zerg start: the ground is the map's HD tile art texel for texel, creep is drawn with the
tileset's creep tiles and its edges, every pixel written, StarCraft's drawing order (south over north, air over ground) and picking by
the art, a selection box, circles and health bars, the fog of war, a remembered Nexus that cannot be picked, an undetected Dark
Templar as a shimmer, the same pixels on 1 and 7 threads, the cost of a 1280x800 frame; a third argument writes its frames),
`fp_nettest` (two games in two threads over localhost TCP: the same
state on every frame of a 2400-frame game with commands, a hero fight and respawns; commands landing on the same frame in both after the
latency; a deliberate state change found on the next frame; a player leaving; free movement with shooting, and the camera's
prediction matching the simulation on every frame; over a relay holding everything 50 ms each way, the latency picked from the
round trip and both games, paced as the window paces them, keeping up with the clock, and falling behind with a latency too short;
the latency table and the waiting indicator's timing; every game recorded and played back, the full game, the one a player leaves and
free movement, plus a single-player FPS game, each frame's state as recorded; built with AddressSanitizer), `fp_trigtest` (mission scenarios
built over the map load raw and as .scm, mission setup, the hero, per-hero tuning, unsupported triggers, all parity maps Victory, enemy behaviour (an allied player's squad leaving the hero alone, a cloaked hero unseen and unheard), the squad missions played
through for each race (the squad following, holding, attacking; the race's scan and airstrike units; the waves; Victory; the hero's death), determinism),
`fp_aitest` (the skirmish AI: its build by 10 minutes, a wave at your base, your selection untouched, two runs equal, difficulty; a
Protoss and a Zerg AI's steps and waves; plus `aiscript.bin` synthetic bytecode and real `TMED`/`Ter3`/`PMED` campaign scripts),
`fp_campaigntest` (the 64-mission catalog, progression persistence, `Set Next Scenario` branching, `OWNR` Rescue Passive, hero priority and respawn, and loading+stepping all 60 playable original StarCraft & Brood War campaign maps from the local install),
`fp_dirtest` (each race's tech table against OpenBW, the economy, a tech path from a bare base, placement, list order, maintain, expansion,
the selection put back; Protoss and Zerg: the economy, Dragoons and Singularity Charge, a Lurker, Zerglings from larvae, a Carrier and a
Reaver armed, a Photon Cannon and a Sunken Colony placed by hand, a Zerg expansion; the command menu's keys and counts; the command icons decoded, malformed files refused), `fp_assettest` (PNG/OGG decode vs independent values, mixer).
Play tests: `tools/playtests.sh` runs every window self-test below, single player and multiplayer (a host and a joiner on
localhost, then the host's recording watched), one line each and a summary; `tools/playtests.sh NAME` runs the ones whose
name contains NAME; the logs go to `out/playtests/`.
Window tests (they open a window briefly): `fp_play ... --selftest-input` for replay, `--game MAP` and `--game MAP --fps --weapons MOD_DIR`
(use `SDL_AUDIODRIVER=dummy` to stay silent); `--autotest` checks collision against OpenBW `is_walkable`. Multiplayer: start
`--game MAP --host PORT --selftest-input` and `--game MAP --join 127.0.0.1:PORT --selftest-input` together; both must pass
(free movement, the default: W walks the hero, the camera stays on it, releasing W stops it; `--fps-order-move` on both for order
mode). The FPS self-test also checks the feedback (tracers, puff, kill marker, no marker on misses, the damage mark for a hit from
behind, the low-HP edges), the minimap's cone, the compass, H and `--fov`. Each writes its
recording into `replays/`; `--game "out/missions/fp demo mission.scm" --mission --selftest-input` (after `build/missions DATA_DIR MAP`) plays the
demo mission: hero, message, objectives, timer, UNDETECTED/DETECTED, O, G, a scan, the command menu (an airstrike, a spent call drawn grey, Backspace), the victory trigger, R; on the squad missions (`fp raynor's raiders.scm`, `fp fenix's vanguard.scm`, `fp hunter killer.scm`) it plays the hero and its
squad: the race's calls on the menu, the squad's page (4), Move here at the crosshair, Follow me, G (Raynor's stim without
research, the Hunter Killer's burrow and back up, Fenix's shields), Victory; on `fp outpost raid.scm` it plays the Ghost: G cloaks, Z scopes (the view zooms), one scoped shot takes 30 of a Marine's 40 HP, Z and G again; `--game MAP --skirmish --selftest-input` plays the command menu
through every page (the mouse aiming while it is open, Marines x6 for Alpha, keep four Medics, research and upgrades refused or levelled,
Alpha's attack aimed at the pick, Esc, a Bunker placed, Expand) and checks the AI, and with `--race protoss` or `--race zerg` the same
with that race's entries (Zealots or Zerglings, its research and upgrades, a Photon Cannon or a Sunken Colony placed); `--watch FILE --selftest-input` plays one: the views switch, it plays to its end, every frame as recorded.
Each self-test also goes into the top-down view: in a replay V, scrolling, the wheel, a click following a unit and the minimap; in
the sandbox a click selecting the Command Center, a box selecting SCVs and RMB sending them; with a hero V (or F in multiplayer) to
command from above (multiplayer: the other base in the fog shows nothing there either) and back; a recording seen from above.
Golden views: `tools/golden.sh LABEL` renders fixed first-person views (`fp_view --spot K`: start locations, map centre,
quarter points; four headings) of one stock map per tileset plus the demo replay into `out/golden/LABEL/*.png` contact sheets,
and a top-down view of each (`*_topdown.png`), to compare rendering before and after a change. `fp_view --print-tileset` prints a map's tileset; `fp_view --heightmap F.ppm` the terrain model
(green floor by height, yellow ramps, red cliffs, grey obstacles, blue water, black void). `build/terrain_survey DATA_DIR [--typemap DIR] MAP...`
prints what a map's terrain data says (levels, unwalkable regions, cv5 types, cliff band depths).

## Roadmap / possible goals
The working plan, with milestones and their status, is [`docs/PLAN.md`](docs/PLAN.md). Ideas beyond it:
- The game modes ahead (spec-ops missions in StarCraft's own triggers; the first-person commander with a production director and
  squads; later the campaigns) are the roadmap in `docs/PLAN.md`, tracked as OpenSpec changes under `openspec/`.
- Weapons beyond the Boltgun (shotgun, heavy bolter, ...: art is in the mod), distinct damage/cooldown per weapon (needs a mod-side weapon layer
  because StarCraft's weapon stats are per unit type), more enemy types and waves, pickups.
- Shadows and the other sprite layers (overlays); rendering the upper cliff tiers.
- Fidelity test against a Remastered-recorded replay with a known outcome.
- Known design risks: the art is isometric so billboards look viewed from above; only one cliff step is drawn, so tall height
  differences look flat.

## Build / run (still frames)
    make                                  # needs OpenBW headers: OPENBW_DIR=../starcraft-data/openbw
    ./build/fp_view --data DATA_DIR --replay demo.rep --frames 6000 --heading 0 --out out/fp.ppm --topdown out/td.ppm [--zoom Z] [--viewer P]
    python3 tools/ppm2png.py out/fp.ppm out/fp.png

## Rendering model (prototype choices, not StarCraft facts)
- 3D models (`--models DIR`, `src/fp_m3.h`, `src/fp_models.h`): finished buildings (including posed Hatchery, Lair and Hive)
  and mineral fields are drawn as StarCraft II `.m3` models from a local copy of the SC Evo Complete mod (its
  `SCEvo_Assets.SC2Mod/Base.SC2Assets` directory; `run.sh` adds it from `MODELS_DIR` when it exists, `NO_MODELS=1` turns it
  off). The models are kitbashes of Blizzard's SC2 art: local use only, never committed. A software rasteriser draws them
  into the same per-pixel depth buffer (diffuse + emissive textures, team colour from the diffuse alpha, skeletal animation
  for units); units and buildings without a model stay sprites. M cycles what is 3D while playing: sprites only, buildings
  and minerals (the default), and buildings + animated 3D units (32 textured unit types + heroes, Stand/Walk/Attack skinning
  driven by OpenBW state; `--model-units` starts there).
  `fp_view --models DIR --model FILE --model-at X,Y,YAW` places any model in a view.
- Eye-level sprites (`--eyelevel DIR`, `Assets::set_eyelevel_dir`): `DIR/main_NNN.anim` is an eye-level version of an HD
  sprite with the same frames (made from the sprite's own frames by `tools/sprite3d/eyelevel_anim.py`, or posed and
  recoloured from SC Evo Complete models by `tools/sprite3d/model_anim.py`). It replaces the original frames unless
  the view looks down on the unit by more than 18 degrees (from a cliff), where the original art, drawn from 31 degrees
  above, is the truer picture. `run.sh` adds `EYELEVEL_DIR` (default `../starcraft-data/eyelevel`) when it exists,
  `NO_EYELEVEL=1` turns it off, L toggles it while playing. Derived from Blizzard data: never committed. 30 units covered
  (all 30 passing `relief_check.py` with 0 bad frames): Marine, Ghost, SCV, Firebat, Medic, Vulture, Siege Tank (hull and
  turret), Wraith, Dropship, Valkyrie, Drone, Zergling, Hydralisk, Lurker, Ultralisk, Defiler, Overlord, Mutalisk, Queen,
  Probe, Zealot, Dragoon, High Templar, Reaver, Shuttle, Scout, Corsair, Carrier, Arbiter.
- All sprites, overlays, shadows and flyers (M4): first person walks `sprites_on_tile_line` with the same fog-of-war rules
  as the top-down view, drawing enemy projectiles, explosions, deaths, remnants, doodad sprites and unit overlays (additive
  effects, warp-in tint, cloak/shimmer). Shadows (`modifier == 10`) are projected onto the terrain floor as decals; flyers
  hover at altitude (`38..63 px`) with shadows underneath. Opaque sprites draw front-to-back into a per-band sprite depth
  buffer (zero overdraw), with close-up size clamping and alpha-weighted bilinear smoothing when magnified.
- Standing doodads and all-tileset skies (M5, M6): placed map obstacle doodads (`cv5` groups `>= 1024`) are rebuilt from
  their HD megatiles with surrounding ground keyed out and drawn as upright quads on their footprints. Water, lava, tar and
  icy water are detected from SD animated palette indices (`1..13`, `248..254`) across all 8 tilesets; each tileset has its
  own sky gradient and horizon fog colour (with world-locked starfields on Space Platform and Twilight).
  The Dragoon's art does not turn (StarCraft draws its body facing the camera in every direction), so its eye-level file
  is drawn from the SC Evo mod's Dragoon instead (`tools/sprite3d/model_anim.py`): posed by its own Stand, Walk and
  Attack at the animation script's poses, seen level in the 17 directions with its body turned to each, recoloured to
  the Remastered palette and lit as the game lights its models, with the original's attack glow. It walks past you
  side-on. `tools/sprite3d/turn_check.py ORIGINAL EYE` checks that a file turns, `relief_check.py ORIGINAL EYE` that it
  has no loose pieces, specks or player-coloured rim. Earlier versions (redrawn by their own depth) are kept in
  `starcraft-data/eyelevel-versions/`. The Zergling, Firebat and Siege Tank hull files are cleaned by
  `tools/sprite3d/anim_tidy.py`:
  - **Zergling:** no fragments under its body or tail.
  - **Firebat:** no red specks in its visor.
  - **Tank hull:** its treads reach the ground, front and back (`--treads`; `eyelevel-versions/tidy-v3`).

  The repaint is kept (`eyelevel-versions/tidy-v1`).
  To edit a unit's eye-level frames by hand: `tools/sprite3d/anim_frames.py export ANIM DIR` writes every frame as a
  PNG. There is one folder per direction, the poses in order, and the player-colour mask in a `team/` folder beside
  each. `import DIR NEW.anim` puts them back; frames left alone stay byte for byte. The Zergling and the Firebat are
  exported in `starcraft-data/eyelevel-edit/` (each with a README.txt and an index sheet).
  `fp_view --spawn TYPE,X,Y[,HEADING[,OWNER]]` (repeatable) places units for test views.
- Turrets (the Siege Tank's, the Goliath's) are units of their own in OpenBW, drawn on their hull: the turret picture's box
  centre on the hull's box centre plus the turret offset OpenBW gives (the hull frame's turret point), turning on its own.
  The offset is OpenBW's table entry for the hull frame drawn here (seen from this camera, not from the original's south).
  With eye-level frames (hull and turret both) it is the hull's turret point in 3D, fitted to the table's 17 directions
  as the original art's camera saw them (the tilt kept in the hull's eye-level file), seen from 5 degrees: the Siege
  Tank's sits 13 px behind the hull's centre and 14 up.
- A unit facing the viewer's left is drawn with the frame of its mirror direction, flipped. The frame is placed at the
  mirror of its place in the sprite box, as the original draws it (`box_w - xoff - w`). This matters most for a turret:
  its picture is up to 7 px ahead of its pivot (the barrels), and placed unflipped it hung 14 px off the back of a
  tank facing left. `fp_fogtest` checks a tank and a Marine facing east and west.
- An image without an HD file of its own is drawn from the file of the first image with the same GRP, names compared
  ignoring case as on Windows (the Lurker, image 921, is `main_920.anim`; the Command Center, 275, is `main_063.anim`).
- Terrain: a heightfield of minitiles (8 px, `src/fp_terrain.h`). Walkable cells sit at their StarCraft level (low/mid/high, 112 px apart);
  floors are one continuous surface (heights at cell corners), so ramps are smooth slopes. StarCraft paints a cliff's face onto the
  map as the band between its foot and its top. The drop stands at the walkable edge, so units on top can look down over it: on natural
  tilesets the band falls steeply right below the edge and runs out as an apron to its foot, the map art draped on it (Titan Reactor's
  approach); on Space Platform and Installation the wall stands at the edge carrying the band's art, the band itself is apron at the
  foot's level. Ramps are long slopes (~20 degrees).
  Obstacles stand 32 px (72 with vf4's "very high" bit) above the floor beside them, as draped mounds on natural tilesets and blocks
  on artificial ones; water lies just below its shore, the space
  platform's void far below. Walls follow the isometric grid's 2:1 edges (the solid/open field is smoothed and contoured, a boundary
  cell holds the straight line through it) instead of 8 px staircases.
- Renderer: each screen column marches its ray through the heightfield front to back, drawing a cell's top where it is below the eye
  and its face where it rises above the cell before; rays go on past cliffs to `--view-dist` (default 3000 px), so high ground shows
  from below at full height and low ground shows from above. Fog closes in toward the view distance. Every pixel keeps its depth, so
  sprites hide behind terrain per pixel and the crosshair picks units and floor points through it.
- Eye 12 px above the floor under the camera; FOV 66 degrees. Units are flat billboards of their HD sprite frame, standing on the floor
  under them on the sprite's median frame bottom (the original renderer centres the box on the position, which drawn upright sinks
  the lower half of the art into the floor). Works with any map OpenBW can load (all
  eight tilesets via their HD DDS data). `--eye PX`, `--level-h PX` and `--view-dist PX` tune the look (fp_play and fp_view).

## HD formats (verified on real 1.23.10.13515 files, 2026-10-17)
- `TileSet/<name>.dds.vr4`: u16 frame count @4 (= number of megatiles, same index space as `.vf4`/`.vx4ex`, 7,038 for Jungle);
  frames from offset 8 as `[u16,u16,u16 w,u16 h,u32 size,DDS]`; every frame is a 128x128 DXT1 DDS (size 8,320). Tile
  index = OpenBW `tiles_mega_tile_index`. Checked: parsing consumes the file exactly; a top-down render is seamless.
- `anim/main_NNN.anim` (NNN = OpenBW main image id): `ANIM`, version 0x204, 7 layers (diffuse DXT5, bright, teamcolor DXT1,
  emissive, normal, specular, ao_depth), one sprite record @0x14c, 16-byte frame records `x,y,xoff,yoff,w,h`. An image with no
  file of its own shares the one of the first image with the same GRP (`arr/images.dat`, `arr/images.tbl`, names ignoring case):
  129 of the 131 such images, the Command Center (main_063) and the Dark Templar (main_129) among them; the two left are a Jungle
  doodad (651) and the Medic's healing effect (968).
  HD pixels are 4x SD pixels (assumed from the tile ratio; billboard sizes look right but this is not verified).
- `TileSet/<name>.dds.grp` (creep edges, the top-down view): u32 file size, u16 frame count (37), u16 0x1004, frames from offset 8 as
  `[u32 0, u16 w, u16 h, u32 size, DDS]`, DXT1 with punch-through alpha; identical on all 8 tilesets. They are the SD creep GRP's
  (`TileSet/<name>.grp`) frames at 4x: a frame lies at 4x the SD frame's offset in the 128-texel tile, moved in so it ends at the
  tile's edge where it would stick out (bottom and right edges: then exactly where the SD frame is). Which frame a tile shows comes
  from which of its 8 neighbours have creep (37 patterns and none).
- Placing HD frames (the top-down view): an image's frame lies in its anim's box as an SD frame lies in its GRP, the box centred on
  the image (sprite position + image offset) and the frame record's `xoff, yoff` / 4 from the box's corner (mirrored for flipped
  frames). Drawn at 1/4 against the 4x terrain tiles, units and buildings stand and size as in StarCraft (by eye; not compared
  against the original pixel for pixel).
- Frame choice for directional images follows OpenBW `set_image_heading`: `off=(dir+4)/8`, mirrored+flipped above 16;
  here `dir` is the unit heading relative to the camera bearing (derived, not yet validated against a known view).

## Verified so far (2026-10-17, Hyprland/Wayland, 12 cores)
- Autotest: walls stop movement at exactly the last 6 px step before the first pixel OpenBW reports unwalkable, in 4 directions;
  a mutant with collision disabled fails it (the wander part alone would not have caught that). Render 2.5 ms at 640x400.
- Live window: 60-79 fps with vsync, letterboxed; scripted input passes. Real human keyboard/mouse feel (sensitivity, pointer
  capture and ESC toggle, speed keys) has NOT been exercised by a person.

## Known limits
- The free camera collides with terrain only; the free-moving hero also with buildings and other players' ground units (not its
  own); a possessed unit and the order-driven FPS hero collide like any StarCraft unit. Near a moving unit the camera's prediction
  of the hero can be off for a frame (the simulation corrects it).
- Block faces (artificial tilesets) read their art inward from the face. Creep animation and animated water cycling are not drawn.
  Beyond the map edge the world continues as a darkened mirror image of the map, then a plain ground plane (scenery only: nothing
  can go there).
- Walkability and height levels are read once per map load; creep-induced changes during play are not tracked.
- Top-down: diffuse art only (no emissive/bright layers, no water animation); a Protoss building warping in is drawn tinted and
  see-through rather than with StarCraft's warp texture; hallucinations are not tinted; the creep tile on each tile is picked by
  us (StarCraft picks at random). Control groups, double-click to select a type, hotkeys and the command card are not there (the
  same few keys as in first person).
- Model additive glows, decals and normal maps are skipped.
