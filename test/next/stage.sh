#!/bin/sh
# stage.sh NAME "STEPS" SECONDS TIME ...: runs the NEX with the steps of stage.lua, and saves a picture at each TIME.
# SPY_HARNESS is the folder of pinesy-harness, SPY_BUILD the build: release (the default) or debug.
: "${SPY_HARNESS:?the folder of pinesy-harness}"
root=$(cd "$(dirname "$0")/../.." && pwd); build=${SPY_BUILD:-release}; name=$1; steps=$2; seconds=$3; shift 3
mkdir -p "$root/build/test"; scn="$root/build/test/$name.scn"
cat > "$scn" <<EOF
put $root/build/$build/SpyVsSpy.nex /spy/spy.nex
put $root/original/SPYVSPY1.TAP /spy/SPYVSPY1.TAP
autostart .cd "/spy"
autostart .nexload spy.nex
no-network
mame -nothrottle
snap $*
seconds $seconds
timeout 90
EOF
SPY_MAP="$root/build/$build/tmp/SpyVsSpy.map" SPY_STAGE="$steps" PINESY_HARNESS_PROBE="$root/test/next/stage.lua" \
    python3 "$SPY_HARNESS/run.py" "$scn" | grep '^run dir\|^exit\|FAIL'
