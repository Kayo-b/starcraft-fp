#!/usr/bin/env bash
# Play tests: every window self-test of fp_play (--selftest-input), single player and multiplayer, one after another,
# each in its own short-lived window, silent. Prints one line per test and a summary; the logs go to out/playtests/.
#
#   tools/playtests.sh            all of them
#   tools/playtests.sh mission    only the ones whose name contains "mission"
#
# Single player: replay, sandbox, fps (free movement), fps-order (order mode), inspect (a Marine, a Siege Tank), director
# (--produce), skirmish
# (Terran, Protoss, Zerg, and a Protoss player against a Zerg AI), and the bundled missions that have a scripted
# self-test (build/missions writes them into out/missions first).
# Multiplayer: a host and a joiner on localhost play the multiplayer plan together, then the host's recording is
# watched (--watch). Uses run.sh, so DATA_DIR, MAPS_DIR, WEAPONS_DIR, MODELS_DIR and the rest apply as there.
set -uo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
filter="${1:-}"
DATA_DIR="${DATA_DIR:-../starcraft-data/casc-scratch/extracted}"
MAPS_DIR="${MAPS_DIR:-$HOME/Games/battlenet/drive_c/Program Files (x86)/StarCraft/Maps}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}"
logs=out/playtests; mkdir -p "$logs"
make -s build/fp_play build/missions >&2 || exit 1
./build/missions "$DATA_DIR" "$MAPS_DIR/(2)Bottleneck.scm" out/missions > "$logs/missions.log" 2>&1 || { echo "build/missions failed: see $logs/missions.log"; exit 1; }

pass=0; fail=0; failed=()
run() { # name, then run.sh arguments
	local name="$1"; shift
	[[ -n "$filter" && "$name" != *"$filter"* ]] && return
	local t0=$SECONDS; timeout 600 ./run.sh "$@" --selftest-input > "$logs/$name.log" 2>&1
	if grep -q "SELFTEST-INPUT PASSED" "$logs/$name.log"; then pass=$((pass + 1)); printf '  ok    %-14s %3ds\n' "$name" $((SECONDS - t0))
	else fail=$((fail + 1)); failed+=("$name"); printf '  FAIL  %-14s %3ds  (%s)\n' "$name" $((SECONDS - t0)) "$logs/$name.log"; grep -E "^  FAIL|ERROR" "$logs/$name.log" | head -5 | sed 's/^/          /'; fi
}

run replay
run sandbox --game "(2)Bottleneck"
run fps --fps
run fps-order --fps --fps-order-move
run inspect --inspect
run inspect-tank --inspect --inspect-unit 5
run director --game "(2)Bottleneck" --produce marine:2
run skirmish --game "(2)Bottleneck" --skirmish
run skirmish-protoss --game "(2)Bottleneck" --skirmish --race protoss
run skirmish-zerg --game "(2)Bottleneck" --skirmish --race zerg
run skirmish-pvz --game "(2)Bottleneck" --skirmish --race protoss --enemy zerg
run mission-demo --game "out/missions/fp demo mission.scm" --mission
run mission-ghost --game "out/missions/fp outpost raid.scm" --mission
run mission-raynor --game "out/missions/fp raynor's raiders.scm" --mission
run mission-fenix --game "out/missions/fp fenix's vanguard.scm" --mission
run mission-hunter-killer --game "out/missions/fp hunter killer.scm" --mission
SC_DIR="${SC_DIR:-$HOME/.wine/drive_c/GOG Games/Starcraft}"
if [[ -f "$SC_DIR/StarCraft.mpq" ]]; then
	run campaign-t1 --campaign terran01 --install "$SC_DIR" --progress "$logs/campaign_progress.txt"
fi

# multiplayer: both games at once, then the recording the host wrote
if [[ -z "$filter" || "multiplayer" == *"$filter"* || "host" == *"$filter"* || "watch" == *"$filter"* ]]; then
	port=$((47000 + RANDOM % 2000)); t0=$SECONDS
	timeout 600 ./run.sh --game "(2)Bottleneck" --host "$port" --name host --record "$logs/net.fpr" --selftest-input > "$logs/host.log" 2>&1 & hp=$!
	sleep 2
	timeout 600 ./run.sh --game "(2)Bottleneck" --join "127.0.0.1:$port" --name join --no-record --selftest-input > "$logs/join.log" 2>&1 & jp=$!
	wait $hp; wait $jp
	for side in host join; do
		if grep -q "SELFTEST-INPUT PASSED" "$logs/$side.log"; then pass=$((pass + 1)); printf '  ok    %-14s %3ds\n' "$side" $((SECONDS - t0))
		else fail=$((fail + 1)); failed+=("$side"); printf '  FAIL  %-14s %3ds  (%s)\n' "$side" $((SECONDS - t0)) "$logs/$side.log"; grep -E "^  FAIL|ERROR" "$logs/$side.log" | head -5 | sed 's/^/          /'; fi
	done
	[[ -f "$logs/net.fpr" ]] && run watch --watch "$logs/net.fpr" --game "$MAPS_DIR/(2)Bottleneck.scm"
fi

echo "playtests: $pass passed, $fail failed${failed[*]:+ (${failed[*]})}"
[[ $fail -eq 0 ]]
