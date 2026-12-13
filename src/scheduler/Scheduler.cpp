#include "Scheduler.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

namespace sched {

namespace {

// Rounds to 1e-6 so that sums like 0.1 + 0.2 do not leave float noise in the
// Gantt chart or in the statistics.
double clean(double value) {
    return std::round(value * 1.0e6) / 1.0e6;
}

bool sameTime(double a, double b) {
    return std::fabs(a - b) < 1.0e-9;
}

// Returns indices sorted by arrival time, then pid. Stable for equal arrivals.

} // namespace

void Timeline::add(int pid, double start, double end) {
    start = clean(start);
    end = clean(end);
    if (end - start <= 1.0e-9) return; // nothing to draw
    if (!segments_.empty()) {
        Segment& last = segments_.back();
        if (last.pid == pid && sameTime(last.end, start)) {
            last.end = end; // glue adjacent blocks of the same process
            return;
        }
    }
    Segment segment;
    segment.pid = pid;
    segment.start = start;
    segment.end = end;
    segments_.push_back(segment);
}

ScheduleResult makeResult(const std::string& algorithmName,
                          const std::vector<Process>& processes,
                          const std::vector<double>& completion,
                          const std::vector<double>& start,
                          const Timeline& timeline) {
    ScheduleResult result;
    result.algorithm = algorithmName;
    result.timeline = timeline.segments();

    double totalWaiting = 0.0;
    double totalTurnaround = 0.0;
    double totalResponse = 0.0;
    double makespan = 0.0;

    for (std::size_t i = 0; i < processes.size(); ++i) {
        const Process& process = processes[i];
        ProcessStat stat;
        stat.pid = process.pid;
        stat.arrival = clean(process.arrival);
        stat.burst = clean(process.burst);
        stat.priority = process.priority;
        stat.start = clean(start[i]);
        stat.completion = clean(completion[i]);
        // turnaround = completion - arrival
        stat.turnaround = clean(stat.completion - stat.arrival);
        // waiting = turnaround - burst
        stat.waiting = clean(stat.turnaround - stat.burst);
        if (stat.waiting < 0.0) stat.waiting = 0.0; // guard against float noise
        // response = first start - arrival
        stat.response = clean(stat.start - stat.arrival);
        if (stat.response < 0.0) stat.response = 0.0;

        totalWaiting += stat.waiting;
        totalTurnaround += stat.turnaround;
        totalResponse += stat.response;
        makespan = std::max(makespan, stat.completion);
        result.stats.push_back(stat);
    }

    const double count = static_cast<double>(processes.size());
    if (count > 0.0) {
        result.avgWaiting = clean(totalWaiting / count);
        result.avgTurnaround = clean(totalTurnaround / count);
        result.avgResponse = clean(totalResponse / count);
    }
    result.makespan = clean(makespan);

    double idle = 0.0;
    for (const Segment& segment : result.timeline) {
        if (segment.pid == kIdlePid) idle += segment.end - segment.start;
    }
    result.idleTime = clean(idle);
    result.cpuUtilization =
        makespan > 0.0 ? clean((makespan - idle) / makespan * 100.0) : 0.0;
    return result;
}

bool validateProcesses(const std::vector<Process>& processes, std::string& error) {
    if (processes.empty()) {
        error = "Add at least one process before running a schedule.";
        return false;
    }
    if (processes.size() > kMaxProcesses) {
        error = "Too many processes. The limit is " + std::to_string(kMaxProcesses) + ".";
        return false;
    }
    std::set<int> seenIds;
    for (std::size_t i = 0; i < processes.size(); ++i) {
        const Process& process = processes[i];
        const std::string where = "Row " + std::to_string(i + 1);
        if (!seenIds.insert(process.pid).second) {
            error = where + ": process id " + std::to_string(process.pid) +
                    " is used twice. Process ids must be unique.";
            return false;
        }
        if (!std::isfinite(process.arrival) || process.arrival < 0.0) {
            error = where + ": arrival time must be zero or more.";
            return false;
        }
        if (!std::isfinite(process.burst) || process.burst <= 0.0) {
            error = where + ": burst time must be greater than zero.";
            return false;
        }
        if (!std::isfinite(process.arrival) || process.arrival > kMaxTime ||
            process.burst > kMaxTime) {
            error = where + ": times above " + std::to_string(static_cast<int>(kMaxTime)) +
                    " are not supported.";
            return false;
        }
        if (process.priority < 0) {
            error = where + ": priority must be zero or more.";
            return false;
        }
    }
    return true;
}

ScheduleResult runAlgorithm(const std::string& name,
                            const std::vector<Process>& processes,
                            double quantum,
                            std::string& error) {
    error.clear();
    if (!validateProcesses(processes, error)) return ScheduleResult{};

    if (name == algorithm::kFcfs) return runFcfs(processes);
    if (name == algorithm::kSjf) return runShortestJobFirst(processes);
    if (name == algorithm::kPriority) return runPriority(processes);
    if (name == algorithm::kRoundRobin) {
        if (!std::isfinite(quantum) || quantum <= 0.0) {
            error = "Round robin needs a time quantum greater than zero.";
            return ScheduleResult{};
        }
        if (quantum > kMaxTime) {
            error = "Time quantum is too large.";
            return ScheduleResult{};
        }
        return runRoundRobin(processes, quantum);
    }
    error = "Unknown algorithm: " + name;
    return ScheduleResult{};
}

} // namespace sched
