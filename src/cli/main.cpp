// main.cpp - command line front end.
// It uses the same engine as the browser build, which makes it easy to check
// results without starting a web server.
//
// Usage:
//   cpu_scheduler                 run the built-in demo data with all algorithms
//   cpu_scheduler <request.json>  run a JSON request exactly like the web page
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "../api/ScheduleApi.h"
#include "../scheduler/Scheduler.h"

namespace {

const char* algorithmLabel(const std::string& name) {
    if (name == "fcfs") return "FCFS";
    if (name == "sjf") return "SJF (non-preemptive)";
    if (name == "rr") return "Round Robin";
    if (name == "priority") return "Priority (non-preemptive)";
    return name.c_str();
}

void printResult(const sched::ScheduleResult& result) {
    std::printf("\n=== %s ===\n", algorithmLabel(result.algorithm));

    std::printf("Gantt: ");
    for (const sched::Segment& segment : result.timeline) {
        const std::string label = segment.pid == sched::kIdlePid
                                      ? "idle"
                                      : "P" + std::to_string(segment.pid);
        std::printf("[%s %.4g-%.4g] ", label.c_str(), segment.start, segment.end);
    }
    std::printf("\n\n");

    std::printf("%-6s %-8s %-7s %-8s %-10s %-12s %-9s %-9s\n", "PID", "Arrival",
                "Burst", "Priority", "Completion", "Turnaround", "Waiting", "Response");
    for (const sched::ProcessStat& stat : result.stats) {
        std::printf("%-6d %-8.4g %-7.4g %-8d %-10.4g %-12.4g %-9.4g %-9.4g\n",
                    stat.pid, stat.arrival, stat.burst, stat.priority, stat.completion,
                    stat.turnaround, stat.waiting, stat.response);
    }
    std::printf("\nAverage waiting time   : %.4g\n", result.avgWaiting);
    std::printf("Average turnaround time: %.4g\n", result.avgTurnaround);
    std::printf("Average response time  : %.4g\n", result.avgResponse);
    std::printf("Makespan               : %.4g\n", result.makespan);
    std::printf("Idle time              : %.4g\n", result.idleTime);
    std::printf("CPU utilization        : %.2f%%\n", result.cpuUtilization);
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) != "--demo") {
        // JSON request mode, same input the browser sends.
        std::ifstream file(argv[1]);
        if (!file) {
            std::fprintf(stderr, "Cannot open %s\n", argv[1]);
            return 1;
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        std::cout << sched::handleRequest(buffer.str()) << "\n";
        return 0;
    }

    // Demo data: mixed arrival times and one longer job.
    const std::vector<sched::Process> processes = {
        {1, 0.0, 6.0, 2},
        {2, 1.0, 8.0, 0},
        {3, 2.0, 4.0, 3},
        {4, 4.0, 3.0, 1},
        {5, 6.0, 2.0, 4},
    };
    const double quantum = 2.0;

    std::string error;
    if (!sched::validateProcesses(processes, error)) {
        std::fprintf(stderr, "Invalid demo data: %s\n", error.c_str());
        return 1;
    }

    printResult(sched::runAlgorithm("fcfs", processes, quantum, error));
    printResult(sched::runAlgorithm("sjf", processes, quantum, error));
    printResult(sched::runAlgorithm("rr", processes, quantum, error));
    printResult(sched::runAlgorithm("priority", processes, quantum, error));
    return 0;
}
