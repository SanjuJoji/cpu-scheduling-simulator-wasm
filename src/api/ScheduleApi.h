// ScheduleApi.h - JSON in, JSON out.
// This is the only function the outside world needs: the WebAssembly build
// exports it to JavaScript and the command line tool calls it directly.
#pragma once

#include <string>

namespace sched {

// Request format:
//   { "algorithm": "fcfs" | "sjf" | "rr" | "priority" | "all",
//     "quantum": 2,                       // only used by "rr"
//     "processes": [ { "pid": 1, "arrival": 0, "burst": 5, "priority": 0 } ] }
//
// Reply format (single algorithm):
//   { "ok": true, "algorithm": "rr", "quantum": 2,
//     "timeline": [ { "pid": 1, "start": 0, "end": 2 } ],
//     "processes": [ { "pid": 1, ..., "completion": 12, "turnaround": 12,
//                      "waiting": 7, "response": 0 } ],
//     "averages": { "waiting": 5.5, "turnaround": 9.5, "response": 3 },
//     "makespan": 20, "idleTime": 0, "cpuUtilization": 100 }
//
// With "algorithm": "all" the reply is { "ok": true, "results": [ ... ] },
// one entry per algorithm, so the comparison view needs a single call.
// Errors always look like { "ok": false, "error": "message" }.
std::string handleRequest(const std::string& requestJson);

} // namespace sched
