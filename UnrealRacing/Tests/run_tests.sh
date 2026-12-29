#!/usr/bin/env bash
# Builds and runs the simulation tests with any C++17 compiler; suites run in parallel.
# Artefacts go to Tests/out.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$here/out"
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wshadow -Werror "$here/core_tests.cpp" -o "$here/out/core_tests"
cd "$here/out"
pids=()
./core_tests core > core.log & pids+=($!)
./core_tests hub > hub.log & pids+=($!)
for i in 0 1 2; do ./core_tests map $i > "map$i.log" & pids+=($!); done
status=0
for p in "${pids[@]}"; do wait "$p" || status=1; done
cat core.log hub.log map0.log map1.log map2.log
[ $status = 0 ] && echo "== every suite passed" || echo "== FAILURES above"
exit $status
