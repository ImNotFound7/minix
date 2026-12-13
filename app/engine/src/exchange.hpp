#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "order_book.hpp"
#include "types.hpp"

namespace minix {

struct PlaceResult {
    Order order;               // state after matching
    std::vector<Trade> fills;  // trades this order caused, in execution order
};

struct CancelResult {
    std::int64_t order_id = 0;
    std::int64_t cancelled_qty = 0;
};

// All symbols, order ids, trade ids and the in-memory trade log.
//
// One mutex serialises every call, so orders are matched strictly one at a time in
// arrival order. That, plus no wall-clock reads, is what makes matching deterministic.
// ponytail: one global lock; per-symbol locks if throughput ever matters.
class Exchange {
public:
    // `price` must already be rounded to the tick.
    PlaceResult place(const std::string& client_order_id, const std::string& symbol, Side side,
                      std::int64_t price, std::int64_t qty);

    // nullopt if the order is unknown, already filled or already cancelled.
    std::optional<CancelResult> cancel(std::int64_t order_id);

    std::vector<Level> bids(const std::string& symbol, std::size_t depth) const;
    std::vector<Level> asks(const std::string& symbol, std::size_t depth) const;

    // Oldest first. limit == 0 means all; otherwise the most recent `limit` trades.
    std::vector<Trade> trades(const std::string& symbol, std::size_t limit) const;

    // Resting orders on one side, across all symbols.
    std::size_t resting(Side side) const;

private:
    mutable std::mutex mutex_;
    std::int64_t next_order_id_ = 1;
    std::int64_t next_trade_id_ = 1;
    std::map<std::string, OrderBook> books_;
    std::map<std::string, std::vector<Trade>> trades_;
};

}  // namespace minix
