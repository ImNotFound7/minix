#include <csignal>
#include <cstdlib>

#include <httplib.h>

#include "api.hpp"
#include "config.hpp"
#include "exchange.hpp"
#include "log.hpp"
#include "metrics.hpp"

int main() {
    // As PID 1 in a container, SIGTERM is ignored unless handled; exit at once so pods stop fast.
    std::signal(SIGTERM, [](int) { std::_Exit(0); });

    const char* tick_env = std::getenv("MINIX_TICK_SIZE");
    const auto tick = minix::parse_tick(tick_env);
    if (!tick) {
        minix::log_event("ERROR", "bad_config",
                         {{"MINIX_TICK_SIZE", tick_env ? tick_env : ""},
                          {"reason", "need a positive multiple of 0.0001"}});
        return 1;
    }

    const char* port_env = std::getenv("MINIX_PORT");
    const int port = port_env ? std::atoi(port_env) : 8081;

    minix::Exchange exchange;
    minix::Metrics metrics;
    httplib::Server server;
    minix::register_routes(server, exchange, metrics, *tick);

    minix::log_event("INFO", "engine_started", {{"port", port}, {"tick_size", minix::from_units(*tick)}});
    if (!server.listen("0.0.0.0", port)) {
        minix::log_event("ERROR", "listen_failed", {{"port", port}});
        return 1;
    }
    return 0;
}
