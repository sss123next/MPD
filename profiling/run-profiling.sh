#!/usr/bin/env bash
#===============================================================================
# Memory profiling of MPD with real music library
#
# Usage: bash run-profiling.sh <off|on>
#
# Performs:
#   1. Copy binary to /tmp (bypass noexec /home)
#   2. Setup /tmp/profiling directories
#   3. Start MPD
#   4. Database check
#   5. Load entire library into queue
#   6. Play 60 tracks (~1 min each) with output switching
#   7. Continuous RSS/memory monitoring via /proc/PID/smaps_rollup
#   8. Shutdown and generate reports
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
BIN="/tmp/mpd-${MODE}-bin"
CONFIG="$PROF/config-${MODE}.conf"
SOCKET="$TMP/${MODE}.sock"
LOG="$TMP/${MODE}.log"
DB_SRC="/home/sss/git/MPD/build/real.db"
DB="$TMP/db-${MODE}.db"
RSS_CSV="$TMP/rss-${MODE}.csv"
SMAPS_LOG="$TMP/smaps-${MODE}.log"
SUMMARY_FILE="$TMP/summary-${MODE}.txt"
PLAYLIST="$PROF/playlists/tracks-60.m3u"

# Setup /tmp environment
mkdir -p "$TMP" "$TMP/playlists"
cp -f "$PLAYLIST" "$TMP/playlists/" 2>/dev/null || true
cp -f "$BIN_SRC" "$BIN"
chmod +x "$BIN"

# Copy playlist to /tmp playlists dir
PLAYLIST_TMP="$TMP/playlists/tracks-60.m3u"

MPC=(mpc -h "$SOCKET")

if [[ ! -x "$BIN" ]]; then
  echo "FATAL: binary not executable at $BIN"
  exit 1
fi

# Clean state (preserve DB)
rm -f "$SOCKET" "$LOG" "$RSS_CSV" "$SMAPS_LOG" 2>/dev/null

# Use existing DB
if [[ ! -f "$DB" ]]; then
  echo "=== Copying reference database ==="
  cp -f "$DB_SRC" "$DB"
fi

#--- Utility functions ---
rss() { awk '/^VmRSS:/{print $2}' "/proc/$1/status" 2>/dev/null || echo 0; }
vmpeak() { awk '/^VmPeak:/{print $2}' "/proc/$1/status" 2>/dev/null || echo 0; }
rss_mb() { awk -v k="$1" 'BEGIN{printf "%.1f", k/1024}'; }
timestamp() { date '+%H:%M:%S'; }
findpid() { pgrep -f "^$BIN" | head -1; }

snapshot_smaps() {
  local label="$1" ph P
  ph=$(findpid)
  [[ -z "$ph" ]] && return
  P=$(rss "$ph")
  echo "=== $(timestamp) SMAP $label RSS=$(rss_mb "$P") MiB pid=$ph ===" >> "$SMAPS_LOG"
  awk '
    /^[0-9a-f]+-[0-9a-f]+ /{ p=($6==""?"[anon-mmap]":$6);
      if(p=="[heap]"||p=="[stack]"||p=="[vvar]"||p=="[vdso]"||p=="[vvar_vclock]") c=p
      else if(p ~ /^\//) c="file-backed"; else c="[anon-mmap]"
      next }
    /^Rss:/{ rss[c]+=$2 }
    END{ for(k in rss) printf "  %9.1f  %s\n", rss[k]/1024, k }
  ' "/proc/$ph/smaps" 2>/dev/null >> "$SMAPS_LOG"
  echo "" >> "$SMAPS_LOG"
}

snapshot_rss() {
  local label="$1" ph P V
  ph=$(findpid)
  [[ -z "$ph" ]] && return
  P=$(rss "$ph")
  V=$(vmpeak "$ph")
  local now
  now=$(date +%s)
  echo "$now,$label,$P,$V" >> "$RSS_CSV"
}

wait_socket() {
  local timeout="$1" msg="$2"
  for i in $(seq 1 "$timeout"); do
    [[ -S "$SOCKET" ]] && { echo "  socket ready after ${i}s"; return 0; }
    sleep 1
  done
  echo "  ERROR: socket not ready after ${timeout}s"
  return 1
}

wait_log_pattern() {
  local pattern="$1" timeout="$2" msg="$3"
  for i in $(seq 1 "$timeout"); do
    grep -q "$pattern" "$LOG" 2>/dev/null && { echo "  $msg after ${i}s"; return 0; }
    sleep 1
  done
  echo "  WARNING: \"$pattern\" not found in ${timeout}s"
  return 1
}

#===============================================================================
# 0. Diagnostics
#===============================================================================
echo "========================================================================"
echo " MPD Memory Profiling — mode: $MODE"
echo " Config: $CONFIG"
echo " Socket: $SOCKET"
echo " Binary: $BIN ($(stat -c %s "$BIN" 2>/dev/null) bytes)"
echo " DB: $DB ($(stat -c %s "$DB" 2>/dev/null) bytes)"
echo "========================================================================"
echo ""

#===============================================================================
# 1. Start MPD
#===============================================================================
echo "=== [1] Starting MPD ==="
"$BIN" "$CONFIG" > "$TMP/${MODE}.stdout" 2>&1 &
MPD_PID=$!
echo "  MPD PID=$MPD_PID"

wait_socket 120 "MPD startup"
MPD_PID=$(findpid)
echo "  MPD PID=$MPD_PID"

# Initial snapshot
snapshot_rss "STARTUP"
snapshot_smaps "STARTUP"
echo ""

#===============================================================================
# 2. Database load
#===============================================================================
echo "=== [2] Database load ==="
DB_SIZE=$(stat -c %s "$DB" 2>/dev/null || echo 0)
echo "  DB file size: $(rss_mb "$DB_SIZE") MB"

if [[ "$MODE" == "off" ]]; then
  # low_memory=no: force full load by accessing DB
  echo "  Loading full DB tree into memory..."
  ${MPC[@]} list artist >/dev/null 2>&1
  sleep 3
fi
# For low_memory=yes: tree is loaded lazily on first access
${MPC[@]} stats >/dev/null 2>&1
sleep 2
snapshot_rss "DB_LOADED"
snapshot_smaps "DB_LOADED"
echo "  Stats: $(${MPC[@]} stats 2>/dev/null | tr '\n' ' ')"
echo ""

#===============================================================================
# 3. Load entire library into queue
#===============================================================================
echo "=== [3] Queue load ==="
${MPC[@]} clear >/dev/null 2>&1 || true
${MPC[@]} add / >/dev/null 2>&1
sleep 20
snapshot_rss "QUEUE_LOADED"
snapshot_smaps "QUEUE_LOADED"
QUEUE_LEN=$(${MPC[@]} playlist 2>/dev/null | wc -l)
echo "  Queue length: $QUEUE_LEN tracks"
echo ""

#===============================================================================
# 4. Play 60 tracks with output switching
#===============================================================================
echo "=== [4] Playback: 60 tracks, ~1 min each ==="

# Disable HTTPD initially, enable PipeWire
${MPC[@]} disable "HTTP Stream" 2>/dev/null || true
${MPC[@]} enable "PipeWire 6ch" 2>/dev/null || true
sleep 1

# Start playback of first track
${MPC[@]} play 1 >/dev/null 2>&1
sleep 2
snapshot_rss "PLAYBACK_START"
snapshot_smaps "PLAYBACK_START"

for track_num in $(seq 1 60); do
  echo "  Track $track_num/60 — $(date '+%H:%M:%S')"

  # Switch outputs according to pattern
  if [[ "$track_num" -le 20 ]]; then
    # Tracks 1-20: PipeWire only
    ${MPC[@]} enable "PipeWire 6ch" 2>/dev/null || true
    ${MPC[@]} disable "HTTP Stream" 2>/dev/null || true
  elif [[ "$track_num" -le 40 ]]; then
    # Tracks 21-40: HTTPD only
    ${MPC[@]} disable "PipeWire 6ch" 2>/dev/null || true
    ${MPC[@]} enable "HTTP Stream" 2>/dev/null || true
  else
    # Tracks 41-60: both
    ${MPC[@]} enable "PipeWire 6ch" 2>/dev/null || true
    ${MPC[@]} enable "HTTP Stream" 2>/dev/null || true
  fi

  # Get current track info
  ${MPC[@]} current 2>/dev/null | head -c 120
  echo ""

  # Advance to next track
  if [[ "$track_num" -gt 1 ]]; then
    ${MPC[@]} next >/dev/null 2>&1
  fi

  # Wait ~30 seconds mid-track, then ~25 seconds
  sleep 30
  snapshot_rss "TRACK${track_num}_MID"
  sleep 25

  # Snapshot at track boundary
  snapshot_rss "TRACK${track_num}_END"

  # Every 10 tracks, take smaps snapshot
  if [[ $((track_num % 10)) -eq 0 ]]; then
    snapshot_smaps "TRACK${track_num}_END"
  fi

  # Periodically curl HTTP stream to verify it serves
  if [[ "$track_num" -gt 20 ]] && [[ $((track_num % 5)) -eq 0 ]]; then
    timeout 5 curl -s --max-time 4 -o /dev/null "http://127.0.0.1:18080/stream" 2>/dev/null &
  fi
done

# Stop playback
${MPC[@]} stop >/dev/null 2>&1
sleep 5
snapshot_rss "PLAYBACK_DONE"
snapshot_smaps "PLAYBACK_DONE"
echo ""

#===============================================================================
# 5. Idle observation (for low_memory unload)
#===============================================================================
echo "=== [5] Idle observation ==="
for idle_sec in $(seq 10 10 60); do
  sleep 10
  snapshot_rss "IDLE_${idle_sec}s"
done
snapshot_smaps "IDLE_60s"

#===============================================================================
# 6. Clear queue
#===============================================================================
echo "=== [6] Clear queue ==="
${MPC[@]} clear >/dev/null 2>&1
sleep 5
snapshot_rss "CLEARED"
snapshot_smaps "CLEARED"

#===============================================================================
# 7. Graceful shutdown
#===============================================================================
echo "=== [7] Shutdown ==="
${MPC[@]} kill 2>/dev/null || true

for i in $(seq 1 30); do
  MPD_PID=$(findpid)
  [[ -z "$MPD_PID" ]] && { echo "  MPD exited after ${i}s"; break; }
  sleep 1
done

# Force kill if still alive
MPD_PID=$(findpid)
if [[ -n "$MPD_PID" ]]; then
  echo "  Force killing MPD..."
  kill -TERM "$MPD_PID" 2>/dev/null
  sleep 2
  kill -0 "$MPD_PID" 2>/dev/null && kill -KILL "$MPD_PID" 2>/dev/null
fi

snapshot_rss "SHUTDOWN"
echo ""

#===============================================================================
# 8. Generate summary
#===============================================================================
echo "=== [8] Generating summary ==="
{
  echo "============================================"
  echo " MPD Memory Profile — mode=$MODE"
  echo " Date: $(date)"
  echo " Binary: $BIN_SRC"
  echo " Config: $CONFIG"
  echo "============================================"
  echo ""

  echo "--- RSS Timeline ---"
  echo "Phase, Epoch, RSS(kB), VmPeak(kB)"
  column -t -s',' "$RSS_CSV" 2>/dev/null || cat "$RSS_CSV"

  echo ""
  PEAK_RSS=$(awk -F',' 'NR>1{print $3}' "$RSS_CSV" 2>/dev/null | sort -rn | head -1)
  PEAK_PHASE=$(grep ",$PEAK_RSS," "$RSS_CSV" 2>/dev/null | head -1 | cut -d',' -f2)
  echo "Peak RSS: $(rss_mb "$PEAK_RSS") MiB (at phase: $PEAK_PHASE)"

  if [[ -f "$DB" ]]; then
    echo "DB file size: $(stat -c %s "$DB" | awk '{printf "%.1f MB", $1/1048576}')"
  fi
  echo "Queue length: $QUEUE_LEN tracks"

  echo ""
  echo "--- Smaps Breakdown ---"
  cat "$SMAPS_LOG" 2>/dev/null || echo "(no smaps data)"

  echo ""
  echo "--- Errors in log ---"
  grep -iE 'error|problem|failed|exception' "$LOG" 2>/dev/null | head -20 || echo "none"

  echo ""
  echo "============================================"
} | tee "$SUMMARY_FILE"

echo ""
echo "=== Profiling complete (mode=$MODE) ==="
echo "Data in $TMP/"
echo "  RSS timeline: $RSS_CSV"
echo "  Smaps: $SMAPS_LOG"
echo "  Summary: $SUMMARY_FILE"
echo "  Log: $LOG"
