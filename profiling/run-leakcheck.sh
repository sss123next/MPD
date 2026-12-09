#!/usr/bin/env bash
#===============================================================================
# ASAN leak detection for MPD
#
# Usage: bash run-leakcheck.sh <off|on>
#===============================================================================

set -uo pipefail

MODE="${1:-}"
if [[ "$MODE" != "off" && "$MODE" != "on" ]]; then
  echo "Usage: $0 <off|on>"
  exit 1
fi

PROF="/home/sss/git/MPD/profiling"
TMP="/tmp/profiling"
BIN_SRC="/home/sss/git/MPD/build-asan/src/mpd"
BIN="/tmp/mpd-asan-${MODE}-bin"
CONFIG="$PROF/config-${MODE}.conf"
SOCKET="$TMP/${MODE}.sock"
LOG="$TMP/${MODE}.log"
ASANLOG="$TMP/asan-${MODE}"
DB_SRC="/home/sss/git/MPD/build/real.db"
DB="$TMP/db-${MODE}.db"
LSAN_SUPP="$TMP/lsan.supp"

mkdir -p "$TMP"
cp -f "$BIN_SRC" "$BIN" 2>/dev/null || cp -f "$BIN_SRC" "$BIN"
chmod +x "$BIN"

# Clean state
rm -f "$SOCKET" "$LOG" "$ASANLOG".* 2>/dev/null
cp -f "$DB_SRC" "$DB" 2>/dev/null || true

# LSAN suppressions for known non-leaks
cat > "$LSAN_SUPP" << 'EOF'
leak:pw_
leak:av_
leak:swr_
leak:curl_global
leak:g_slice
leak:g_malloc
EOF

export ASAN_OPTIONS="detect_leaks=1:halt_on_error=0:abort_on_error=0:log_path=${ASANLOG}:strict_string_checks=1:detect_stack_use_after_return=1:leak_check_at_exit=1:use_stacks=0"
export LSAN_OPTIONS="suppressions=${LSAN_SUPP}:print_suppressions=0"

MPC=(mpc -h "$SOCKET")

echo "====================================================================="
echo " ASAN Leak Detection — mode: $MODE"
echo " Binary: $BIN"
echo "====================================================================="

"$BIN" "$CONFIG" > "$TMP/asan-${MODE}.stdout" 2>&1 &
MPD_PID=$!
echo "MPD PID=$MPD_PID"

for i in $(seq 1 60); do
  [[ -S "$SOCKET" ]] && { echo "Socket ready after ${i}s"; break; }
  sleep 1
done
[[ -S "$SOCKET" ]] || { echo "FAILED"; tail -20 "$LOG"; exit 1; }

echo "=== DB load ==="
${MPC[@]} list artist >/dev/null 2>&1; sleep 2

echo "=== Queue load ==="
${MPC[@]} clear >/dev/null 2>&1; ${MPC[@]} add / >/dev/null 2>&1; sleep 10

echo "=== Play 10 tracks ==="
${MPC[@]} play 1 >/dev/null 2>&1; sleep 3

for tnum in $(seq 1 10); do
  if [[ "$tnum" -le 3 ]]; then
    ${MPC[@]} enable "PipeWire 6ch" 2>/dev/null; ${MPC[@]} disable "HTTP Stream" 2>/dev/null
  elif [[ "$tnum" -le 6 ]]; then
    ${MPC[@]} disable "PipeWire 6ch" 2>/dev/null; ${MPC[@]} enable "HTTP Stream" 2>/dev/null
  else
    ${MPC[@]} enable "PipeWire 6ch" 2>/dev/null; ${MPC[@]} enable "HTTP Stream" 2>/dev/null
  fi
  [[ "$tnum" -gt 1 ]] && ${MPC[@]} next >/dev/null 2>&1
  sleep 5
done

${MPC[@]} stop >/dev/null 2>&1; sleep 2
${MPC[@]} clear >/dev/null 2>&1; sleep 2
${MPC[@]} kill 2>/dev/null || true

for i in $(seq 1 30); do
  kill -0 "$MPD_PID" 2>/dev/null || { echo "Exited after ${i}s"; break; }
  sleep 1
done
kill -0 "$MPD_PID" 2>/dev/null && kill -TERM "$MPD_PID" 2>/dev/null
sleep 2
kill -0 "$MPD_PID" 2>/dev/null && kill -KILL "$MPD_PID" 2>/dev/null
wait "$MPD_PID" 2>/dev/null || true

echo ""
echo "=== ASAN Reports ==="
for af in "$ASANLOG".*; do
  [[ -f "$af" ]] || continue
  echo "--- $(basename "$af") ---"
  cat "$af"
  echo ""
done

# Summary
if ls "$ASANLOG".* >/dev/null 2>&1; then
  DIRECT=$(grep -c 'Direct leak' "$ASANLOG".* 2>/dev/null || echo 0)
  INDIRECT=$(grep -c 'Indirect leak' "$ASANLOG".* 2>/dev/null || echo 0)
  echo "=== Leak summary: $DIRECT direct, $INDIRECT indirect ==="
  echo ""
  echo "=== Unsuppressed leaks ==="
  grep -B1 -A5 'Direct leak\|Indirect leak' "$ASANLOG".* 2>/dev/null | head -100
else
  echo "=== No ASAN reports — no leaks detected ==="
fi
