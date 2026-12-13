// test_scheduler.cpp - unit tests for the scheduling engine.
// Small self-contained test runner: no external framework needed.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../src/api/ScheduleApi.h"
#include "../src/scheduler/Json.h"
#include "../src/scheduler/Scheduler.h"

namespace {

int failures = 0;
int checks = 0;

void check(bool condition, const std::string& what) {
    ++checks;
    if (!condition) {
        ++failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

void checkClose(double actual, double expected, const std::string& what) {
    ++checks;
    if (std::fabs(actual - expected) > 1.0e-6) {
        ++failures;
        std::printf("  FAIL: %s (expected %.6f, got %.6f)\n", what.c_str(), expected,
                    actual);
    }
}

// Finds the statistics of one pid inside a result.
const sched::ProcessStat* statOf(const sched::ScheduleResult& result, int pid) {
    for (const sched::ProcessStat& stat : result.stats) {
        if (stat.pid == pid) return &stat;
    }
    return nullptr;
}

void checkTimeline(const sched::ScheduleResult& result, const std::string& name) {
    const std::vector<sched::Segment>& timeline = result.timeline;
    check(!timeline.empty(), name + ": timeline is not empty");
    for (std::size_t i = 0; i < timeline.size(); ++i) {
        check(timeline[i].end > timeline[i].start, name + ": segment has positive length");
        if (i > 0) {
            checkClose(timeline[i].start, timeline[i - 1].end,
                       name + ": segments are contiguous, no gaps or overlaps");
            check(timeline[i].pid != timeline[i - 1].pid,
                  name + ": neighbouring segments use different processes");
        }
    }
    // The busy time plus the idle time must add up to the makespan.
    double busy = 0.0;
    for (const sched::Segment& segment : timeline) {
        if (segment.pid != sched::kIdlePid) busy += segment.end - segment.start;
    }
    checkClose(busy + result.idleTime, result.makespan, name + ": busy + idle = makespan");
}

std::vector<sched::Process> sample() {
    // P1(0,5) P2(1,3) P3(2,8) P4(3,6)
    return {{1, 0.0, 5.0, 0}, {2, 1.0, 3.0, 0}, {3, 2.0, 8.0, 0}, {4, 3.0, 6.0, 0}};
}

void testFcfs() {
    std::printf("FCFS\n");
    std::string error;
    const sched::ScheduleResult result = sched::runAlgorithm("fcfs", sample(), 0.0, error);
    check(error.empty(), "fcfs: no error");

    // Order P1, P2, P3, P4 -> completions 5, 8, 16, 22
    check(result.stats.size() == 4, "fcfs: four results");
    checkClose(statOf(result, 1)->completion, 5.0, "fcfs: P1 completion");
    checkClose(statOf(result, 2)->completion, 8.0, "fcfs: P2 completion");
    checkClose(statOf(result, 3)->completion, 16.0, "fcfs: P3 completion");
    checkClose(statOf(result, 4)->completion, 22.0, "fcfs: P4 completion");
    checkClose(statOf(result, 2)->turnaround, 7.0, "fcfs: P2 turnaround");
    checkClose(statOf(result, 3)->waiting, 6.0, "fcfs: P3 waiting");
    checkClose(result.avgWaiting, 5.75, "fcfs: average waiting");
    checkClose(result.avgTurnaround, 11.25, "fcfs: average turnaround");
    checkClose(result.cpuUtilization, 100.0, "fcfs: full CPU use");
    checkTimeline(result, "fcfs");
}

void testSjf() {
    std::printf("SJF non-preemptive\n");
    std::string error;
    const sched::ScheduleResult result = sched::runAlgorithm("sjf", sample(), 0.0, error);
    check(error.empty(), "sjf: no error");

    // t=0 only P1 is ready -> 0-5. Then P2(3), P4(6), P3(8) -> 5-8, 8-14, 14-22.
    double completion = 0.0;
    for (const sched::ProcessStat& stat : result.stats) {
        completion = std::max(completion, stat.completion);
    }
    checkClose(statOf(result, 1)->completion, 5.0, "sjf: P1 completion");
    checkClose(statOf(result, 2)->completion, 8.0, "sjf: P2 completion");
    checkClose(statOf(result, 4)->completion, 14.0, "sjf: P4 completion");
    checkClose(statOf(result, 3)->completion, 22.0, "sjf: P3 completion");
    checkClose(statOf(result, 4)->waiting, 5.0, "sjf: P4 waiting");
    checkClose(result.avgWaiting, 5.25, "sjf: average waiting");
    checkClose(result.avgTurnaround, 10.75, "sjf: average turnaround");
    checkTimeline(result, "sjf");
}

void testRoundRobin() {
    std::printf("Round robin (quantum 2)\n");
    std::string error;
    const sched::ScheduleResult result = sched::runAlgorithm("rr", sample(), 2.0, error);
    check(error.empty(), "rr: no error");

    // 0-2 P1, 2-4 P2, 4-6 P3, 6-8 P1, 8-10 P4, 10-11 P2, 11-13 P3,
    // 13-14 P1, 14-16 P4, 16-18 P3, 18-20 P4, 20-22 P3.
    check(result.timeline.size() >= 12, "rr: slice count matches the quantum");
    checkClose(statOf(result, 2)->completion, 11.0, "rr: P2 completion");
    checkClose(statOf(result, 1)->completion, 14.0, "rr: P1 completion");
    checkClose(statOf(result, 4)->completion, 20.0, "rr: P4 completion");
    checkClose(statOf(result, 3)->completion, 22.0, "rr: P3 completion");
    checkClose(statOf(result, 3)->waiting, 12.0, "rr: P3 waiting");
    checkClose(result.avgWaiting, 9.75, "rr: average waiting");
    checkClose(statOf(result, 1)->response, 0.0, "rr: P1 response");
    checkClose(statOf(result, 4)->response, 5.0, "rr: P4 response time");
    checkTimeline(result, "rr");

    // A quantum larger than every burst must behave like FCFS.
    const sched::ScheduleResult wide = sched::runAlgorithm("rr", sample(), 100.0, error);
    checkClose(wide.avgWaiting, 5.75, "rr: big quantum equals FCFS average waiting");
    checkTimeline(wide, "rr-big-quantum");

    // Invalid quantum is rejected.
    std::string quantumError;
    sched::runAlgorithm("rr", sample(), 0.0, quantumError);
    check(!quantumError.empty(), "rr: zero quantum is rejected");
}

void testPriority() {
    std::printf("Priority non-preemptive\n");
    std::string error;
    // P1(0,4,prio 3) P2(1,3,prio 1) P3(2,1,prio 4) P4(4,2,prio 2)
    const std::vector<sched::Process> processes = {
        {1, 0.0, 4.0, 3}, {2, 1.0, 3.0, 1}, {3, 2.0, 1.0, 4}, {4, 4.0, 2.0, 2}};
    const sched::ScheduleResult result =
        sched::runAlgorithm("priority", processes, 0.0, error);
    check(error.empty(), "priority: no error");
    // t=0 only P1 -> 0-4. Then P2 (priority 1) -> 4-7, P4 (2) -> 7-9, P3 (4) -> 9-10.
    checkClose(statOf(result, 1)->completion, 4.0, "priority: P1 completion");
    checkClose(statOf(result, 2)->completion, 7.0, "priority: P2 completion");
    checkClose(statOf(result, 4)->completion, 9.0, "priority: P4 completion");
    checkClose(statOf(result, 3)->completion, 10.0, "priority: P3 completion");
    checkClose(result.makespan, 10.0, "priority: makespan");
    checkTimeline(result, "priority");
}

void testIdleCpu() {
    std::printf("Idle CPU periods\n");
    std::string error;
    const std::vector<sched::Process> processes = {{1, 0.0, 2.0, 0}, {2, 10.0, 3.0, 0}};
    const sched::ScheduleResult fcfs = sched::runAlgorithm("fcfs", processes, 0.0, error);
    check(fcfs.timeline.size() == 3, "fcfs idle: three segments (P1, idle, P2)");
    checkClose(fcfs.timeline[1].start, 2.0, "fcfs idle: idle starts after P1");
    checkClose(fcfs.timeline[1].end, 10.0, "fcfs idle: idle ends at the next arrival");
    check(fcfs.timeline[1].pid == sched::kIdlePid, "fcfs idle: middle segment is idle");
    checkClose(fcfs.idleTime, 8.0, "fcfs idle: idle time");
    checkClose(fcfs.makespan, 13.0, "fcfs idle: makespan");
    checkClose(fcfs.cpuUtilization, 38.461538, "fcfs idle: CPU utilization");
    checkTimeline(fcfs, "fcfs-idle");

    const sched::ScheduleResult sjf = sched::runAlgorithm("sjf", processes, 0.0, error);
    checkClose(sjf.avgWaiting, 0.0, "sjf idle: average waiting");

    const sched::ScheduleResult rr = sched::runAlgorithm("rr", processes, 1.0, error);
    checkClose(rr.avgWaiting, 0.0, "rr idle: average waiting");
    checkTimeline(rr, "rr-idle");

    const sched::ScheduleResult priority =
        sched::runAlgorithm("priority", processes, 0.0, error);
    checkClose(priority.avgTurnaround, 2.5, "priority idle: average turnaround");
}

void testValidation() {
    std::printf("Input validation\n");
    std::string error;

    check(!sched::validateProcesses({}, error), "validation: empty list is rejected");

    check(!sched::validateProcesses({{1, 0.0, 3.0, 0}, {1, 2.0, 1.0, 0}}, error),
          "validation: duplicate pid is rejected");
    check(error.find("unique") != std::string::npos, "validation: duplicate message");

    check(!sched::validateProcesses({{1, 0.0, 0.0, 0}}, error),
          "validation: zero burst is rejected");

    check(!sched::validateProcesses({{1, -1.0, 3.0, 0}}, error),
          "validation: negative arrival is rejected");

    check(!sched::validateProcesses({{1, 0.0, 3.0, -2}}, error),
          "validation: negative priority is rejected");

    check(sched::validateProcesses({{1, 0.0, 3.0, 0}}, error), "validation: valid input passes");

    sched::runAlgorithm("nope", {{1, 0.0, 3.0, 0}}, 1.0, error);
    check(!error.empty(), "validation: unknown algorithm is rejected");
}

void testApi() {
    std::printf("JSON API\n");
    const std::string request =
        R"({"algorithm":"all","quantum":2,"processes":[)"
        R"({"pid":1,"arrival":0,"burst":5,"priority":0},)"
        R"({"pid":2,"arrival":1,"burst":3,"priority":2},)"
        R"({"pid":3,"arrival":2,"burst":8,"priority":1}]})";

    const std::string reply = sched::handleRequest(request);
    json::Value value;
    std::string error;
    check(json::parse(reply, value, error), "api: reply is valid JSON");

    const json::Value* ok = value.find("ok");
    check(ok != nullptr && ok->type == json::Value::Type::Bool && ok->boolValue,
          "api: reply says ok");

    const json::Value* results = value.find("results");
    check(results != nullptr && results->isArray() && results->arrayValue.size() == 4,
          "api: comparison returns four algorithms");

    if (results != nullptr && results->arrayValue.size() == 4) {
        const json::Value& fcfs = results->arrayValue[0];
        double waiting = -1.0;
        const json::Value* averages = fcfs.find("averages");
        if (averages != nullptr) averages->find("waiting")->asNumber(waiting);
        // FCFS on this input: completions 5, 8, 16 -> waiting 0, 4, 6 -> average 3.333
        checkClose(waiting, 3.3333, "api: FCFS average waiting from the reply");

        const json::Value* timeline = fcfs.find("timeline");
        check(timeline != nullptr && timeline->isArray() && !timeline->arrayValue.empty(),
              "api: timeline present");
    }

    // Single-algorithm replies must also be one flat, valid JSON object.
    const std::string single =
        R"({"algorithm":"rr","quantum":2,"processes":[{"pid":1,"arrival":0,"burst":2,"priority":0}]})";
    const std::string singleReply = sched::handleRequest(single);
    json::Value singleValue;
    check(json::parse(singleReply, singleValue, error),
          "api: single-algorithm reply is valid JSON");
    check(singleValue.find("averages") != nullptr,
          "api: single-algorithm reply has averages at the top level");
    check(singleValue.find("timeline") != nullptr,
          "api: single-algorithm reply has the timeline at the top level");

    // Numbers sent as strings must be accepted, because form inputs are strings.
    const std::string stringRequest =
        R"({"algorithm":"fcfs","processes":[{"pid":"1","arrival":"0","burst":"4"}]})";
    check(sched::handleRequest(stringRequest).find("\"ok\":true") != std::string::npos,
          "api: numeric strings are accepted");

    // Bad input must give a readable error, not a crash.
    check(sched::handleRequest("not json").find("\"ok\":false") != std::string::npos,
          "api: invalid JSON gives an error");
    check(sched::handleRequest(R"({"algorithm":"fcfs","processes":[]})")
              .find("\"ok\":false") != std::string::npos,
          "api: empty process list gives an error");
    check(sched::handleRequest(R"({"algorithm":"fcfs","processes":[{"pid":1,"arrival":0,"burst":0}]})")
              .find("\"ok\":false") != std::string::npos,
          "api: zero burst gives an error");
}

} // namespace

int main() {
    testFcfs();
    testSjf();
    testRoundRobin();
    testPriority();
    testIdleCpu();
    testValidation();
    testApi();

    std::printf("\n%d checks, %d failure(s)\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
