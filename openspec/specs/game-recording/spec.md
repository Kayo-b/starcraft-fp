# game-recording Specification

## Purpose
Records a game so it can be watched again exactly, frame for frame, including what StarCraft's own replays cannot
hold (the heroes and their free movement and shots), and watched through either player's eyes.

## Requirements

### Requirement: Two-player games are recorded by default
Every two-player game SHALL be recorded into `replays/` unless `--no-record` is given; `--record FILE` names the file.
A single-player game SHALL be recorded only with `--record FILE`. Verified by `fp_nettest` and the multiplayer window
self-test.

#### Scenario: A two-player game
- **WHEN** a two-player game ends without recording options
- **THEN** a `.fpr` file for it exists in `replays/`

### Requirement: A recording holds everything needed to replay it
A recording SHALL hold the setup as the lobby left it (map path and CRC, slots, players, names, random seed, FPS
settings), every command of both players with the frame it took effect on, the state hash after every frame, and the
end. Leaving or dropping SHALL be recorded where the other game was seen gone. Verified by `fp_nettest`.

#### Scenario: The joiner leaves
- **WHEN** a game in which the joiner left on frame 120 is played back
- **THEN** the joiner leaves on frame 120 in the playback and the host wins

### Requirement: Playback is exact
`--watch FILE` SHALL replay the recording with the same setup and the recorded commands on their frames, and compare
every frame's state hash. It SHALL reach the recording's last frame with the same end (kills, deaths, winner) as the
live game. On a difference it SHALL stop with "went its own way at frame N". Verified by `fp_nettest` (sessions 1, 3,
4 and a single-player FPS game).

#### Scenario: Watching a recorded session
- **WHEN** a recorded two-player session is watched
- **THEN** every frame's hash matches and the end equals the live game's

### Requirement: Recordings require the same program and map
Playback SHALL refuse a recording made by another protocol version, or when the map file's CRC differs from the
recorded one. The error names which. `--game MAP` SHALL name where the map is if it has moved.

#### Scenario: Map edited since
- **WHEN** a recording is watched with a map file whose CRC differs from the recorded one
- **THEN** playback refuses with a message saying the map file is not the one the game was recorded on

### Requirement: Watching through a player's eyes
While watching, 1 and 2 SHALL show the game through that player's eyes (their hero, their fog of war) and 0 SHALL show
all of it. The replay controls apply otherwise. Verified by the recording window self-test (`--watch FILE
--selftest-input`).

#### Scenario: Switching viewpoint
- **WHEN** the watcher presses 2
- **THEN** the view is the second player's hero with their fog of war

### Requirement: Crashed games play as far as they were written
A recording SHALL be flushed every 240 frames, so the recording of a game whose program crashed plays back to its
last flushed frame, without an end record. Untested.

#### Scenario: Crash mid-game
- **WHEN** a game crashes at frame 1000
- **THEN** its recording plays back to frame 960

### Requirement: Damaged recordings are refused
Loading a recording SHALL fail with a message when its setup is impossible: a mode other than 0-2, or player slots
not two different ones below 8. A command record from a slot past 11 SHALL end the part that plays, as a file cut
short does. Verified by `fp_gametest`.

#### Scenario: Slot 9
- **WHEN** a recording names player slot 9 as its owner
- **THEN** loading it fails with "impossible setup" and nothing is played
