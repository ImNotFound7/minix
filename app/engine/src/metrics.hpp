#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace minix {

// Prometheus text-format metrics, written by hand. Names follow docs/interfaces.md.
struct Metrics {
    std::atomic<std::uint64_t> buy_accepted{0};
    std::atomic<std::uint64_t> buy_rejected{0};
    std::atomic<std::uint64_t> sell_accepted{0};
    std::atomic<std::uint64_t> sell_rejected{0};
    std::atomic<std::uint64_t> trades{0};

    std::string render() const {
        std::string out;
        out += "# HELP minix_orders_total Orders received by POST /orders.\n";
        out += "# TYPE minix_orders_total counter\n";
        out += "minix_orders_total{side=\"buy\",result=\"accepted\"} " + std::to_string(buy_accepted.load()) + "\n";
        out += "minix_orders_total{side=\"buy\",result=\"rejected\"} " + std::to_string(buy_rejected.load()) + "\n";
        out += "minix_orders_total{side=\"sell\",result=\"accepted\"} " + std::to_string(sell_accepted.load()) + "\n";
        out += "minix_orders_total{side=\"sell\",result=\"rejected\"} " + std::to_string(sell_rejected.load()) + "\n";
        out += "# HELP minix_trades_total Trades executed.\n";
        out += "# TYPE minix_trades_total counter\n";
        out += "minix_trades_total " + std::to_string(trades.load()) + "\n";
        return out;
    }
};

}  // namespace minix
