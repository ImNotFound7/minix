#include <csignal>
#include <cstdio>
#include <cstdlib>

#include <httplib.h>

#include "api.hpp"
#include "config.hpp"
#include "exchange.hpp"
#include "metrics.hpp"

int main() {
    // As PID 1 in a container, SIGTERM is ignored unless handled; exit at once so pods stop fast.
    std::signal(SIGTERM, [](int) { std::_Exit(0); });

    const char* tick_env = std::getenv("MINIX_TICK_SIZE");
    const auto tick = minix::parse_tick(tick_env);
    if (!tick) {
        std::fprintf(stderr, "invalid MINIX_TICK_SIZE '%s': need a positive multiple of 0.0001\n", tick_env);
        return 1;
    }

    const char* port_env = std::getenv("MINIX_PORT");
    const int port = port_env ? std::atoi(port_env) : 8081;

    minix::Exchange exchange;
    minix::Metrics metrics;
    httplib::Server server;
    minix::register_routes(server, exchange, metrics, *tick);

    std::printf("minix-engine listening on :%d, tick size %.4f\n", port, minix::from_units(*tick));
    std::fflush(stdout);
    if (!server.listen("0.0.0.0", port)) {
        std::fprintf(stderr, "cannot listen on port %d\n", port);
        return 1;
    }
    return 0;
}
