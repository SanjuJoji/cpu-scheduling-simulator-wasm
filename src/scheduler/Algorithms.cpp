// Algorithms.cpp - the four scheduling policies.
// Every function fills a completion time and a first-start time per process,
// then hands them to makeResult() which computes all statistics.
#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>

#include "Scheduler.h"

namespace sched {

namespace {

// Rounds to 1e-6 so float noise does not leak into the timeline.
double clean(double value) {
    return std::round(value * 1.0e6) / 1.0e6;
}

bool sameTime(double a, double b) {
    return std::fabs(a - b) < 1.0e-9;
}

// Index of the unfinished process that arrives first, used when the CPU goes idle.
std::size_t nextArrival(const std::vector<Process>& processes,
                        const std::vector<bool>& done) {
    std::size_t best = processes.size();
    for (std::size_t i = 0; i < processes.size(); ++i) {
        if (done[i]) continue;
        if (best == processes.size() || processes[i].arrival < processes[best].arrival) {
            best = i;
        } else if (sameTime(processes[i].arrival, processes[best].arrival) &&
                   processes[i].pid < processes[best].pid) {
            best = i;
        }
    }
    return best;
}

// Shared core of shortest job first and priority: both pick one process among
// the arrived ones, they only differ in the comparison used.
template <typename Compare>
ScheduleResult runNonPreemptive(const std::string& algorithmName,
                                const std::vector<Process>& processes,
                                Compare better) {
    const std::size_t n = processes.size();
    std::vector<bool> done(n, false);
    std::vector<double> completion(n, 0.0);
    std::vector<double> start(n, 0.0);
    Timeline timeline;

    double time = 0.0;
    std::size_t finished = 0;
    while (finished < n) {
        // Pick the best process that has already arrived.
        std::size_t chosen = n;
        for (std::size_t i = 0; i < n; ++i) {
            if (done[i] || processes[i].arrival > time + 1.0e-9) continue;
            if (chosen == n || better(processes[i], processes[chosen])) chosen = i;
        }

        if (chosen == n) {
            // Nothing is ready: the CPU stays idle until the next arrival.
            const std::size_t upcoming = nextArrival(processes, done);
            if (upcoming == n) break;
            const double nextTime = clean(processes[upcoming].arrival);
            if (nextTime > time) timeline.add(kIdlePid, time, nextTime);
            time = std::max(time, nextTime);
            continue;
        }

        start[chosen] = time;
        time = clean(time + processes[chosen].burst);
        completion[chosen] = time;
        timeline.add(processes[chosen].pid, start[chosen], time);
        done[chosen] = true;
        ++finished;
    }

    return makeResult(algorithmName, processes, completion, start, timeline);
}

} // namespace

// First come, first served: processes run in arrival order, one after another.
ScheduleResult runFcfs(const std::vector<Process>& processes) {
    const std::size_t n = processes.size();
    std::vector<std::size_t> order(n);
    for (std::size_t i = 0; i < n; ++i) order[i] = i;
    // Arrival order; equal arrivals keep their input order.
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        if (!sameTime(processes[a].arrival, processes[b].arrival)) {
            return processes[a].arrival < processes[b].arrival;
        }
        return processes[a].pid < processes[b].pid;
    });

    std::vector<double> completion(n, 0.0);
    std::vector<double> start(n, 0.0);
    Timeline timeline;

    double time = 0.0;
    for (const std::size_t index : order) {
        if (time < processes[index].arrival) {
            timeline.add(kIdlePid, time, processes[index].arrival); // idle CPU period
            time = processes[index].arrival;
        }
        start[index] = time;
        time = clean(time + processes[index].burst);
        completion[index] = time;
        timeline.add(processes[index].pid, start[index], time);
    }

    return makeResult(algorithm::kFcfs, processes, completion, start, timeline);
}

// Non-preemptive shortest job first: always pick the arrived process with the
// smallest burst time. Ties go to the earlier arrival, then to the smaller pid.
ScheduleResult runShortestJobFirst(const std::vector<Process>& processes) {
    return runNonPreemptive("sjf", processes, [](const Process& a, const Process& b) {
        if (!sameTime(a.burst, b.burst)) return a.burst < b.burst;
        if (!sameTime(a.arrival, b.arrival)) return a.arrival < b.arrival;
        return a.pid < b.pid;
    });
}

// Non-preemptive priority scheduling: the arrived process with the smallest
// priority number runs next (0 is the highest priority).
ScheduleResult runPriority(const std::vector<Process>& processes) {
    return runNonPreemptive("priority", processes, [](const Process& a, const Process& b) {
        if (a.priority != b.priority) return a.priority < b.priority;
        if (!sameTime(a.arrival, b.arrival)) return a.arrival < b.arrival;
        return a.pid < b.pid;
    });
}

// Round robin: ready processes form a queue and each turn gets at most
// `quantum` time units. A process that is not finished goes to the back of
// the queue after the processes that arrived during its slice.
ScheduleResult runRoundRobin(const std::vector<Process>& processes, double quantum) {
    const std::size_t n = processes.size();
    std::vector<bool> done(n, false);
    std::vector<bool> queued(n, false);
    std::vector<double> remaining(n, 0.0);
    std::vector<double> completion(n, 0.0);
    std::vector<double> start(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) remaining[i] = processes[i].burst;

    // Indices sorted by arrival, used to enqueue processes as time goes on.
    std::vector<std::size_t> order(n);
    for (std::size_t i = 0; i < n; ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        if (!sameTime(processes[a].arrival, processes[b].arrival)) {
            return processes[a].arrival < processes[b].arrival;
        }
        return processes[a].pid < processes[b].pid;
    });

    Timeline timeline;
    std::deque<std::size_t> queue;
    std::size_t nextToEnqueue = 0;
    double time = 0.0;
    std::size_t finished = 0;

    // Moves every process that has arrived by `time` into the ready queue.
    auto enqueueArrivals = [&]() {
        while (nextToEnqueue < n && processes[order[nextToEnqueue]].arrival <= time + 1.0e-9) {
            const std::size_t index = order[nextToEnqueue++];
            if (!done[index] && !queued[index]) {
                queue.push_back(index);
                queued[index] = true;
            }
        }
    };

    while (finished < n) {
        enqueueArrivals();
        if (queue.empty()) {
            // Idle until something arrives.
            if (nextToEnqueue >= n) break;
            const double nextTime = clean(processes[order[nextToEnqueue]].arrival);
            if (nextTime > time) timeline.add(kIdlePid, time, nextTime);
            time = std::max(time, nextTime);
            continue;
        }

        const std::size_t index = queue.front();
        queue.pop_front();
        const double slice = std::min(quantum, remaining[index]);
        if (remaining[index] >= processes[index].burst - 1.0e-9) {
            start[index] = time; // first time this process gets the CPU
        }
        timeline.add(processes[index].pid, time, time + slice);
        time = clean(time + slice);
        remaining[index] = clean(remaining[index] - slice);

        // Processes that arrived during the slice are placed before the
        // preempted process, as the classic round robin definition states.
        enqueueArrivals();

        if (remaining[index] <= 1.0e-9) {
            completion[index] = time;
            done[index] = true;
            queued[index] = false;
            ++finished;
        } else {
            queue.push_back(index);
        }
    }

    return makeResult(algorithm::kRoundRobin, processes, completion, start, timeline);
}

} // namespace sched
