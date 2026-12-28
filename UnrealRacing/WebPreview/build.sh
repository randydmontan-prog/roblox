#!/usr/bin/env bash
# Compiles the shared C++ core to WebAssembly (needs Emscripten's em++ on PATH).
set -euo pipefail
cd "$(dirname "$0")"
em++ -std=c++17 -O3 bridge.cpp -o core.js -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_NAME=ApexCore \
  -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web -sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAP32,UTF8ToString -fno-exceptions
