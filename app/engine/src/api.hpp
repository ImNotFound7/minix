#pragma once

#include <cstdint>

#include <httplib.h>

#include "exchange.hpp"
#include "metrics.hpp"

namespace minix {

// Registers every engine route from docs/interfaces.md on `server`.
// Kept apart from main() so tests can start a real server in-process.
void register_routes(httplib::Server& server, Exchange& exchange, Metrics& metrics, std::int64_t tick);

}  // namespace minix
