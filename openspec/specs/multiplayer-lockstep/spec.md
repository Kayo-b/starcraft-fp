# multiplayer-lockstep Specification

## Purpose
Two players, each on their own computer, play one game over TCP. Both run the whole simulation and only commands
travel, so the two games stay identical frame for frame.

## Requirements

### Requirement: Hosting and joining
`--host [PORT]` SHALL wait for one player on the port (default 6112) for as long as it takes; `--join HOST[:PORT]`
SHALL retry for a minute. Both SHALL load the same map file. Each player picks a race (`--race`) and a name
(`--name`, default the user name), and each game SHALL know the other player's name. Verified by `fp_nettest`.

#### Scenario: Two games connect
- **WHEN** one game hosts and the other joins it on localhost
- **THEN** both games agree on the slots and each knows the other player's name

### Requirement: Start checks
The game SHALL start only when both sides have the same program protocol version, the same map (CRC) and the same FPS
settings (`--fire-rate`, `--range`, `--speed`, `--fps-move-shoot`). Otherwise it SHALL refuse with a message naming
what differs. Checked by `fp_nettest`'s sessions using matching settings; the mismatch messages are untested.

#### Scenario: Different map files
- **WHEN** the joiner loads a different map file from the host's
- **THEN** the game does not start, and both players are told the maps differ

### Requirement: Melee start with a hero each
Each player SHALL start with StarCraft's melee start (a town hall, 4 workers, 50 minerals; Terran supply 4/10) plus
their race's FPS hero next to it. Victory and defeat SHALL follow melee rules: a player who loses every building is
defeated. Verified by `fp_gametest` (melee start) and `fp_nettest`.

#### Scenario: Terran start
- **WHEN** a Terran player's game starts
- **THEN** they have 1 Command Center, 4 SCVs, 50 minerals, supply 4/10 and Jim Raynor's Marine

### Requirement: Commands take effect on the same frame in both games
Every command of either player SHALL be applied in both games on the same frame, a fixed latency after it was given,
and never earlier. Verified by `fp_nettest`.

#### Scenario: Training a worker
- **WHEN** the host orders an SCV trained on frame F with latency 2
- **THEN** both games spend the minerals on the same frame, which is no earlier than F + 2

### Requirement: Latency from the round trip
The host SHALL ping in the lobby until 12 round trips are in or 3 s have passed, and from their 90th percentile pick
1 + ceil((rtt/2 + 25 ms) / 42 ms) frames, clamped to 2..8. `--latency N` on the host (1..8) SHALL fix it instead. The
joiner SHALL take the host's latency, which stays fixed for the game. Verified by `fp_nettest`.

#### Scenario: Localhost
- **WHEN** two games connect over localhost with automatic latency
- **THEN** the latency is 2 frames

#### Scenario: A 100 ms relay
- **WHEN** the round trip is about 100 ms
- **THEN** the latency is 3 frames for both games

### Requirement: Desync is detected
Both games SHALL compare a hash of the game state every frame. On a difference, both SHALL stop with "out of sync at
frame N", naming the first frame whose states differ. Verified by `fp_nettest` (a change made in one game).

#### Scenario: One game altered
- **WHEN** one game's state is changed outside the command path
- **THEN** both games stop and report the first differing frame

### Requirement: Pacing keeps both games on the clock
Both games SHALL keep up with the clock and seldom wait for each other. A game blocked on the other drops the time
rather than catching up later. Verified by `fp_nettest` over a 50 ms-each-way relay.

#### Scenario: Over a slow link
- **WHEN** two games play 8 s over a relay holding everything 50 ms each way
- **THEN** both keep up with the clock and spend little time blocked

### Requirement: Waiting indicator
"Waiting for NAME..." SHALL show after 0.3 s standing still, or when 40% of about the last second went to waiting. It
SHALL clear after 1 s of running without either, and SHALL NOT blink on short stops. Verified by `fp_nettest`.

#### Scenario: Short stops
- **WHEN** the game stops for 0.2 s every 2.2 s
- **THEN** the indicator never shows

#### Scenario: A half-second stop
- **WHEN** the game stops once for 0.5 s
- **THEN** the indicator shows once, for about a second after the stop

### Requirement: Heroes respawn
A dead hero SHALL come back at its player's start location after 10 s, retrying every second if there is no room.
The HUD shows hero kills : deaths, and both games SHALL count the same. Verified by `fp_nettest`.

#### Scenario: Hero killed
- **WHEN** a player's hero dies
- **THEN** it reappears at their start location 10 s later, and both games count the death

### Requirement: Leaving and dropping
Q SHALL leave the game: the other player wins and their game goes on alone. The remaining game SHALL tell a player who
left from one who dropped. Verified by `fp_nettest` (the joiner leaving on frame 120).

#### Scenario: The joiner leaves
- **WHEN** the joiner quits on frame 120
- **THEN** the host's game continues, knows the joiner left, and the host wins

### Requirement: Game controls are restricted
In a two-player game, pause, simulation speed and restart SHALL be off. F SHALL switch between the hero and
commanding the base from above. The round trip SHALL be shown in the HUD, measured every 0.5 s. Verified by the
multiplayer window self-test.

#### Scenario: Pause key
- **WHEN** a player presses P in a two-player game
- **THEN** the game does not pause
