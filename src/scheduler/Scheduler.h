// Scheduler.h - the public interface of the scheduling engine.
// The web page, the command line tool and the unit tests all go through these
// functions, so the behaviour is identical everywhere.
#pragma once

#include <string>
#include <vector>

#include "Types.h"

namespace sched {

// Upper bound on the number of processes accepted in one run.
constexpr std::size_t kMaxProcesses = 100;
// Largest single time value accepted (arrival or burst), in time units.
constexpr double kMaxTime = 1.0e6;

// Checks pid uniqueness, non-negative arrival, positive burst and
// non-negative priority. Returns true when the input is valid; otherwise
// fills `error` with a message that can be shown to the user.
bool validateProcesses(const std::vector<Process>& processes, std::string& error);

// Runs one algorithm by name ("fcfs", "sjf", "rr", "priority").
// `quantum` is only used by round robin. On failure returns an empty result
// and fills `error`.
ScheduleResult runAlgorithm(const std::string& name,
                            const std::vector<Process>& processes,
                            double quantum,
                            std::string& error);

// Algorithm implementations. They assume the input was already validated.
ScheduleResult runFcfs(const std::vector<Process>& processes);
ScheduleResult runShortestJobFirst(const std::vector<Process>& processes);
ScheduleResult runRoundRobin(const std::vector<Process>& processes, double quantum);
ScheduleResult runPriority(const std::vector<Process>& processes);

// --- Building blocks shared by the algorithms -----------------------------

// Collects Gantt segments and joins neighbouring segments of the same process
// so the chart does not show needless splits.
class Timeline {
  public:
    // Adds the block [start, end] for `pid`. Empty blocks are ignored.
    void add(int pid, double start, double end);
    const std::vector<Segment>& segments() const { return segments_; }

  private:
    std::vector<Segment> segments_;
};

// Turns completion/start times into a finished result with statistics and
// averages. `completion` and `start` are indexed like `processes`.
ScheduleResult makeResult(const std::string& algorithmName,
                          const std::vector<Process>& processes,
                          const std::vector<double>& completion,
                          const std::vector<double>& start,
                          const Timeline& timeline);

} // namespace sched
