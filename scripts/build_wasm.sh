#!/usr/bin/env bash
# Builds the C++ engine to WebAssembly for the web page.
# Needs Emscripten: https://emscripten.org/docs/getting_started/downloads.html
set -euo pipefail

cd "$(dirname "$0")/.."

if ! command -v em++ >/dev/null 2>&1; then
  echo "error: em++ was not found on PATH." >&2
  echo "Install Emscripten and run 'source ./emsdk_env.sh' first." >&2
  exit 1
fi

mkdir -p web/wasm

em++ -std=c++17 -O3 --bind \
  src/bindings/WasmBindings.cpp \
  src/api/ScheduleApi.cpp \
  src/scheduler/Scheduler.cpp \
  src/scheduler/Algorithms.cpp \
  src/scheduler/Json.cpp \
  -o web/wasm/scheduler.js \
  -sMODULARIZE=1 \
  -sEXPORT_NAME=createSchedulerModule \
  -sENVIRONMENT=web \
  -sALLOW_MEMORY_GROWTH=1

echo "Wrote web/wasm/scheduler.js and web/wasm/scheduler.wasm"
