#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace minix {

// Fixed-bucket histogram in Prometheus format. Lock-free: one atomic per bucket.
class LatencyHistogram {
public:
    static constexpr std::size_t kBuckets = 9;
    static constexpr std::array<double, kBuckets> kBounds{0.0005, 0.001, 0.0025, 0.005, 0.01,
                                                          0.025,  0.05,  0.1,    0.25};
    static constexpr std::array<const char*, kBuckets> kLabels{"0.0005", "0.001", "0.0025", "0.005", "0.01",
                                                               "0.025",  "0.05",  "0.1",    "0.25"};

    void observe(double seconds) {
        std::size_t i = 0;
        while (i < kBuckets && seconds > kBounds[i]) {
            ++i;
        }
        counts_[i].fetch_add(1);  // i == kBuckets is the +Inf bucket
        sum_ns_.fetch_add(static_cast<std::uint64_t>(seconds * 1e9));
    }

    std::string render(const std::string& name) const {
        std::string out;
        std::uint64_t cumulative = 0;
        for (std::size_t i = 0; i < kBuckets; ++i) {
            cumulative += counts_[i].load();
            out += name + "_bucket{le=\"" + kLabels[i] + "\"} " + std::to_string(cumulative) + "\n";
        }
        cumulative += counts_[kBuckets].load();
        out += name + "_bucket{le=\"+Inf\"} " + std::to_string(cumulative) + "\n";
        char sum[64];
        std::snprintf(sum, sizeof sum, "%.9f", static_cast<double>(sum_ns_.load()) / 1e9);
        out += name + "_sum " + sum + "\n";
        out += name + "_count " + std::to_string(cumulative) + "\n";
        return out;
    }

private:
    std::array<std::atomic<std::uint64_t>, kBuckets + 1> counts_{};
    std::atomic<std::uint64_t> sum_ns_{0};
};

// Prometheus text-format metrics, written by hand. Names follow docs/interfaces.md.
struct Metrics {
    std::atomic<std::uint64_t> buy_accepted{0};
    std::atomic<std::uint64_t> buy_rejected{0};
    std::atomic<std::uint64_t> sell_accepted{0};
    std::atomic<std::uint64_t> sell_rejected{0};
    std::atomic<std::uint64_t> trades{0};
    LatencyHistogram latency;

    // Book depth is read from the exchange at scrape time, so it is passed in.
    std::string render(std::size_t bid_depth, std::size_t ask_depth) const {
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
        out += "# HELP minix_order_latency_seconds Time to handle one POST /orders.\n";
        out += "# TYPE minix_order_latency_seconds histogram\n";
        out += latency.render("minix_order_latency_seconds");
        out += "# HELP minix_book_depth Resting orders across all symbols.\n";
        out += "# TYPE minix_book_depth gauge\n";
        out += "minix_book_depth{side=\"bid\"} " + std::to_string(bid_depth) + "\n";
        out += "minix_book_depth{side=\"ask\"} " + std::to_string(ask_depth) + "\n";
        return out;
    }
};

}  // namespace minix
