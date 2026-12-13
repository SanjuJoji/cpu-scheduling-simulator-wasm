#include "ScheduleApi.h"

#include <cmath>
#include <cstdlib>
#include <vector>

#include "../scheduler/Json.h"
#include "../scheduler/Scheduler.h"

namespace sched {

namespace {

std::string errorReply(const std::string& message) {
    json::Writer writer;
    writer.beginObject();
    writer.key("ok");
    writer.value(false);
    writer.key("error");
    writer.value(message);
    writer.endObject();
    return writer.str();
}

// Reads a number that may arrive either as a JSON number or as a string,
// because form inputs send strings.
bool readNumber(const json::Value* value, double& out) {
    if (value == nullptr) return false;
    if (value->isNumber()) {
        out = value->numberValue;
        return true;
    }
    if (value->isString()) {
        const std::string& text = value->stringValue;
        if (text.empty()) return false;
        char* end = nullptr;
        const double parsed = std::strtod(text.c_str(), &end);
        if (end == nullptr || *end != '\0') return false;
        out = parsed;
        return true;
    }
    return false;
}

bool readInteger(const json::Value* value, int& out) {
    double parsed = 0.0;
    if (!readNumber(value, parsed)) return false;
    if (!std::isfinite(parsed)) return false;
    if (std::fabs(parsed - std::round(parsed)) > 1.0e-9) return false; // not whole
    out = static_cast<int>(std::round(parsed));
    return true;
}

// Writes the fields of one result into the current JSON object.
void writeResultFields(json::Writer& writer, const ScheduleResult& result) {
    writer.key("algorithm");
    writer.value(result.algorithm);

    writer.key("timeline");
    writer.beginArray();
    for (const Segment& segment : result.timeline) {
        writer.beginObject();
        writer.key("pid");
        writer.value(segment.pid);
        writer.key("start");
        writer.value(segment.start);
        writer.key("end");
        writer.value(segment.end);
        writer.endObject();
    }
    writer.endArray();

    writer.key("processes");
    writer.beginArray();
    for (const ProcessStat& stat : result.stats) {
        writer.beginObject();
        writer.key("pid");
        writer.value(stat.pid);
        writer.key("arrival");
        writer.value(stat.arrival);
        writer.key("burst");
        writer.value(stat.burst);
        writer.key("priority");
        writer.value(stat.priority);
        writer.key("start");
        writer.value(stat.start);
        writer.key("completion");
        writer.value(stat.completion);
        writer.key("turnaround");
        writer.value(stat.turnaround);
        writer.key("waiting");
        writer.value(stat.waiting);
        writer.key("response");
        writer.value(stat.response);
        writer.endObject();
    }
    writer.endArray();

    writer.key("averages");
    writer.beginObject();
    writer.key("waiting");
    writer.value(result.avgWaiting);
    writer.key("turnaround");
    writer.value(result.avgTurnaround);
    writer.key("response");
    writer.value(result.avgResponse);
    writer.endObject();

    writer.key("makespan");
    writer.value(result.makespan);
    writer.key("idleTime");
    writer.value(result.idleTime);
    writer.key("cpuUtilization");
    writer.value(result.cpuUtilization);
}

// Wraps one result in its own object, used by the comparison reply.
void writeResult(json::Writer& writer, const ScheduleResult& result) {
    writer.beginObject();
    writeResultFields(writer, result);
    writer.endObject();
}

} // namespace

std::string handleRequest(const std::string& requestJson) {
    json::Value request;
    std::string parseError;
    if (!json::parse(requestJson, request, parseError)) {
        return errorReply("The request is not valid JSON: " + parseError);
    }
    if (!request.isObject()) return errorReply("The request must be a JSON object.");

    const json::Value* algorithmValue = request.find("algorithm");
    std::string algorithmName = algorithm::kFcfs;
    if (algorithmValue != nullptr) {
        if (!algorithmValue->asString(algorithmName)) {
            return errorReply("'algorithm' must be a string.");
        }
    }
    if (algorithmName != "all" && algorithmName != algorithm::kFcfs &&
        algorithmName != algorithm::kSjf && algorithmName != algorithm::kRoundRobin &&
        algorithmName != algorithm::kPriority) {
        return errorReply("Unknown algorithm '" + algorithmName + "'.");
    }

    double quantum = 2.0;
    const json::Value* quantumValue = request.find("quantum");
    if (quantumValue != nullptr && !readNumber(quantumValue, quantum)) {
        return errorReply("'quantum' must be a number.");
    }

    const json::Value* processList = request.find("processes");
    if (processList == nullptr || !processList->isArray()) {
        return errorReply("'processes' must be an array.");
    }

    std::vector<Process> processes;
    for (std::size_t i = 0; i < processList->arrayValue.size(); ++i) {
        const json::Value& item = processList->arrayValue[i];
        const std::string where = "Process " + std::to_string(i + 1) + ": ";
        if (!item.isObject()) return errorReply(where + "expected an object.");
        Process process;
        if (!readInteger(item.find("pid"), process.pid)) {
            return errorReply(where + "process id must be a whole number.");
        }
        if (!readNumber(item.find("arrival"), process.arrival)) {
            return errorReply(where + "arrival time is missing or not a number.");
        }
        if (!readNumber(item.find("burst"), process.burst)) {
            return errorReply(where + "burst time is missing or not a number.");
        }
        const json::Value* priorityValue = item.find("priority");
        if (priorityValue != nullptr) {
            if (!readInteger(priorityValue, process.priority)) {
                return errorReply(where + "priority must be a whole number.");
            }
        }
        processes.push_back(process);
    }

    std::string runError;
    json::Writer writer;
    if (algorithmName == "all") {
        // Comparison mode: run every algorithm with the same input.
        const char* names[] = {algorithm::kFcfs, algorithm::kSjf, algorithm::kRoundRobin,
                               algorithm::kPriority};
        std::vector<ScheduleResult> results;
        for (const char* name : names) {
            ScheduleResult result = runAlgorithm(name, processes, quantum, runError);
            if (!runError.empty()) return errorReply(runError);
            results.push_back(result);
        }
        writer.beginObject();
        writer.key("ok");
        writer.value(true);
        writer.key("quantum");
        writer.value(quantum);
        writer.key("results");
        writer.beginArray();
        for (const ScheduleResult& result : results) writeResult(writer, result);
        writer.endArray();
        writer.endObject();
        return writer.str();
    }

    const ScheduleResult result = runAlgorithm(algorithmName, processes, quantum, runError);
    if (!runError.empty()) return errorReply(runError);

    writer.beginObject();
    writer.key("ok");
    writer.value(true);
    writer.key("quantum");
    writer.value(quantum);
    writeResultFields(writer, result); // single algorithm: flat reply
    writer.endObject();
    return writer.str();
}

} // namespace sched
