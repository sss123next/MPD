#!/usr/bin/env bash
#===============================================================================
# Run full ON profiling chain after OFF finishes
#===============================================================================

set -uo pipefail

PROF="/home/sss/git/MPD/profiling"
TMP="/tmp/profiling"

echo "====================================================================="
echo " Starting ON profiling chain"
echo " low_memory=yes, lazy_queue=yes, max_loaded_songs=64"
echo "====================================================================="

# Step 1: Kill any remaining OFF MPD
echo "=== Cleanup ==="
pkill -f '/tmp/mpd-off-bin' 2>/dev/null || true
sleep 3
# Also kill any stale sockets
rm -f "$TMP/off.sock" 2>/dev/null

# Wait for port 18080 to be free
for i in $(seq 1 30); do
  if ! ss -tlnp 2>/dev/null | grep -q ':18080'; then
    echo "Port 18080 free after ${i}s"
    break
  fi
  sleep 1
done

# Step 2: Clean ON state
rm -f "$TMP/on.sock" "$TMP/on.log" "$TMP/on.state" "$TMP/rss-on.csv" "$TMP/smaps-on.log" 2>/dev/null

# Step 3: Copy DB
cp -f /home/sss/git/MPD/build/real.db "$TMP/db-on.db"

# Step 4: Run ON profiling
echo "=== Starting ON profiling at $(date '+%H:%M:%S') ==="
bash "$PROF/run-profiling.sh" on 2>&1

echo "=== ON profiling completed at $(date '+%H:%M:%S') ==="
