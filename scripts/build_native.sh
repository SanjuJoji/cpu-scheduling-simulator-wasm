#!/usr/bin/env bash
# Builds the command line tool and the unit tests with a normal C++ compiler.
set -euo pipefail

cd "$(dirname "$0")/.."

CXX=${CXX:-g++}
FLAGS=(-std=c++17 -O2 -Wall -Wextra)

mkdir -p build

"$CXX" "${FLAGS[@]}" \
  src/cli/main.cpp \
  src/api/ScheduleApi.cpp \
  src/scheduler/Scheduler.cpp \
  src/scheduler/Algorithms.cpp \
  src/scheduler/Json.cpp \
  -o build/cpu_scheduler
echo "Wrote build/cpu_scheduler"

"$CXX" "${FLAGS[@]}" \
  tests/test_scheduler.cpp \
  src/api/ScheduleApi.cpp \
  src/scheduler/Scheduler.cpp \
  src/scheduler/Algorithms.cpp \
  src/scheduler/Json.cpp \
  -o build/test_scheduler
echo "Wrote build/test_scheduler"
