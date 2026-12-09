#!/usr/bin/env bash
#===============================================================================
# Massif heap profiling — short session, detailed heap structure
#
# Usage: bash run-massif.sh <off|on>
#===============================================================================

set -uo pipefail

MODE="${1:-}"
if [[ "$MODE" != "off" && "$MODE" != "on" ]]; then
  echo "Usage: $0 <off|on>"
  exit 1
fi

PROF="/home/sss/git/MPD/profiling"
TMP="/tmp/profiling"
BIN_SRC="/home/sss/git/MPD/build-full/src/mpd"
BIN="/tmp/mpd-massif-${MODE}-bin"
CONFIG="$PROF/config-${MODE}.conf"
SOCKET="$TMP/${MODE}.sock"
LOG="$TMP/${MODE}.log"
DB_SRC="/home/sss/git/MPD/build/real.db"
DB="$TMP/db-${MODE}.db"
MASSIF_OUT="$TMP/massif-${MODE}.out"
MASSIF_TXT="$TMP/massif-${MODE}.txt"

mkdir -p "$TMP"
cp -f "$BIN_SRC" "$BIN"; chmod +x "$BIN"
rm -f "$SOCKET" "$LOG" "$MASSIF_OUT" "$MASSIF_TXT" 2>/dev/null
cp -f "$DB_SRC" "$DB" 2>/dev/null || true

MPC=(mpc -h "$SOCKET")

echo "====================================================================="
echo " Massif Heap Profiling — mode: $MODE"
echo "====================================================================="

# Start MPD under valgrind massif
valgrind --tool=massif \
  --massif-out-file="$MASSIF_OUT" \
  --time-unit=milliseconds \
  --detailed-freq=10 \
  --max-snapshots=200 \
  --stacks=yes \
  "$BIN" "$CONFIG" > "$TMP/massif-${MODE}.stdout" 2>&1 &
VG_PID=$!
echo "Valgrind PID=$VG_PID"

for i in $(seq 1 180); do
  [[ -S "$SOCKET" ]] && { echo "Socket ready after ${i}s"; break; }
  sleep 1
done
[[ -S "$SOCKET" ]] || { echo "FAILED"; tail -10 "$LOG"; kill -TERM "$VG_PID" 2>/dev/null; exit 1; }

echo "=== DB load ==="
${MPC[@]} list artist >/dev/null 2>&1; sleep 3

echo "=== Queue load (first 500 tracks via playlist) ==="
${MPC[@]} clear >/dev/null 2>&1
# Create a temp playlist with first 500 tracks for fast loading
head -500 /home/sss/git/MPD/build/real-playlists/t1.m3u > "$TMP/massif-500.m3u" 2>/dev/null
${MPC[@]} load "$TMP/massif-500.m3u" >/dev/null 2>&1 || {
  # Fallback: add tracks one by one if load fails
  echo "  mpc load failed, adding individually..."
  while IFS= read -r uri; do
    ${MPC[@]} add "$uri" >/dev/null 2>&1 || true
  done < <(head -500 /home/sss/git/MPD/build/real-playlists/t1.m3u)
}
sleep 5

echo "=== Play 5 tracks ==="
${MPC[@]} play 1 >/dev/null 2>&1; sleep 3
for tnum in $(seq 1 5); do
  if [[ "$tnum" -le 2 ]]; then
    ${MPC[@]} enable "PipeWire 6ch" 2>/dev/null; ${MPC[@]} disable "HTTP Stream" 2>/dev/null
  elif [[ "$tnum" -le 4 ]]; then
    ${MPC[@]} disable "PipeWire 6ch" 2>/dev/null; ${MPC[@]} enable "HTTP Stream" 2>/dev/null
  else
    ${MPC[@]} enable "PipeWire 6ch" 2>/dev/null; ${MPC[@]} enable "HTTP Stream" 2>/dev/null
  fi
  [[ "$tnum" -gt 1 ]] && ${MPC[@]} next >/dev/null 2>&1
  echo "  Track $tnum/5"
  sleep 15
done

${MPC[@]} stop >/dev/null 2>&1; sleep 2
${MPC[@]} kill 2>/dev/null || true

for i in $(seq 1 60); do
  kill -0 "$VG_PID" 2>/dev/null || { echo "Valgrind exited after ${i}s"; break; }
  sleep 1
done
kill -0 "$VG_PID" 2>/dev/null && kill -TERM "$VG_PID" 2>/dev/null
sleep 2
kill -0 "$VG_PID" 2>/dev/null && kill -KILL "$VG_PID" 2>/dev/null
wait "$VG_PID" 2>/dev/null || true

echo ""
if [[ -f "$MASSIF_OUT" ]]; then
  ms_print "$MASSIF_OUT" > "$MASSIF_TXT" 2>&1
  echo "=== Massif Output ==="
  head -150 "$MASSIF_TXT"
  echo ""
  echo "=== Peak snapshot ==="
  grep -A10 "Peak" "$MASSIF_TXT" | head -15
else
  echo "ERROR: massif output not found"
fi
