// WasmBindings.cpp - the JavaScript bridge.
// Emscripten compiles this file together with the scheduling engine and
// exposes runSchedule() as a normal JavaScript function.
#include <string>

#include <emscripten/bind.h>

#include "../api/ScheduleApi.h"

EMSCRIPTEN_BINDINGS(cpu_scheduler) {
    // JS: Module.runSchedule(JSON.stringify(request)) -> JSON string
    emscripten::function("runSchedule", &sched::handleRequest);
}
