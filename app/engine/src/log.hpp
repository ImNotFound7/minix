#pragma once

#include <chrono>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>

#include <nlohmann/json.hpp>

namespace minix {

// One JSON object per line on stdout, for Filebeat -> Logstash -> Kibana.
// Field names match the gateway's logs so one Kibana index pattern covers both.
// The wall clock is read only here, never by matching, so trades stay deterministic.
inline void log_event(const char* level, const char* event, nlohmann::json fields = nlohmann::json::object()) {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const std::time_t secs = system_clock::to_time_t(now);
    const int ms = static_cast<int>(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
    std::tm utc{};
    gmtime_r(&secs, &utc);
    char ts[32];
    const std::size_t n = std::strftime(ts, sizeof ts, "%Y-%m-%dT%H:%M:%S", &utc);
    std::snprintf(ts + n, sizeof ts - n, ".%03dZ", ms);

    fields["ts"] = ts;
    fields["level"] = level;
    fields["service"] = "engine";
    fields["event"] = event;
    const std::string line = fields.dump() + "\n";

    static std::mutex mu;  // httplib serves requests on a thread pool
    std::lock_guard<std::mutex> lock(mu);
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fflush(stdout);
}

}  // namespace minix
