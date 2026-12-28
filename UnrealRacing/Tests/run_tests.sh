#!/usr/bin/env bash
# Builds and runs the simulation tests with any C++17 compiler. Artefacts go to Tests/out.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$here/out"
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wshadow -Werror "$here/core_tests.cpp" -o "$here/out/core_tests"
cd "$here/out" && ./core_tests
