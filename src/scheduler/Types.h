// Types.h - shared data model for the CPU scheduling simulator.
// Everything in this header is plain C++ (no Emscripten), so the same code
// builds for the browser (WebAssembly), the native CLI and the unit tests.
#pragma once

#include <vector>

namespace sched {

// A process given by the user.
//   pid      : unique process id, shown in the Gantt chart
//   arrival  : time at which the process becomes ready (>= 0)
//   burst    : total CPU time the process needs (> 0)
//   priority : smaller number means higher priority (>= 0)
struct Process {
    int pid = 0;
    double arrival = 0.0;
    double burst = 0.0;
    int priority = 0;
};

// One block of CPU time in the Gantt chart.
// pid == kIdlePid means the CPU was idle (nothing was ready to run).
struct Segment {
    int pid = -1;
    double start = 0.0;
    double end = 0.0;
};

constexpr int kIdlePid = -1;

// Per-process timing results. All values are absolute time units, except
// turnaround and waiting, which are durations.
struct ProcessStat {
    int pid = 0;
    double arrival = 0.0;
    double burst = 0.0;
    int priority = 0;
    double start = 0.0;      // first time the process got the CPU
    double completion = 0.0; // time the process finished
    double turnaround = 0.0; // completion - arrival
    double waiting = 0.0;    // turnaround - burst
    double response = 0.0;   // start - arrival
};

// Complete outcome of one algorithm run.
struct ScheduleResult {
    std::string algorithm;
    std::vector<Segment> timeline;
    std::vector<ProcessStat> stats; // same order as the input processes
    double avgWaiting = 0.0;
    double avgTurnaround = 0.0;
    double avgResponse = 0.0;
    double makespan = 0.0;   // completion time of the last process
    double idleTime = 0.0;   // total time the CPU did nothing
    double cpuUtilization = 0.0; // busy / makespan, percent (0..100)
};

// Names accepted by runAlgorithm().
namespace algorithm {
constexpr const char* kFcfs = "fcfs";
constexpr const char* kSjf = "sjf";           // shortest job first, non-preemptive
constexpr const char* kRoundRobin = "rr";     // round robin with time quantum
constexpr const char* kPriority = "priority"; // non-preemptive priority
} // namespace algorithm

} // namespace sched
