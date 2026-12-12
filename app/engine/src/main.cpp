#include <csignal>
#include <cstdio>
#include <cstdlib>

#include <httplib.h>

#include "metrics.hpp"

int main() {
    // As PID 1 in a container, SIGTERM is ignored unless handled; exit at once so pods stop fast.
    std::signal(SIGTERM, [](int) { std::_Exit(0); });

    const char* port_env = std::getenv("MINIX_PORT");
    const int port = port_env ? std::atoi(port_env) : 8081;

    minix::Metrics metrics;
    httplib::Server server;

    const auto up = [](const httplib::Request&, httplib::Response& res) {
        res.set_content(R"({"status":"UP"})", "application/json");
    };
    server.Get("/health/live", up);
    server.Get("/health/ready", up);
    server.Get("/metrics", [&metrics](const httplib::Request&, httplib::Response& res) {
        res.set_content(metrics.render(), "text/plain; version=0.0.4");
    });

    std::printf("minix-engine listening on :%d\n", port);
    std::fflush(stdout);
    if (!server.listen("0.0.0.0", port)) {
        std::fprintf(stderr, "cannot listen on port %d\n", port);
        return 1;
    }
    return 0;
}
