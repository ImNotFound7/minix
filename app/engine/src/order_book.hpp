#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

#include "types.hpp"

namespace minix {

struct Level {
    std::int64_t price = 0;
    std::int64_t qty = 0;     // total remaining quantity at this price
    std::int64_t orders = 0;  // number of resting orders at this price
};

// The book for one symbol. Not thread-safe: Exchange serialises every call.
//
// Each side is a map from price to a FIFO queue. The map gives price priority
// (best price first), the queue gives time priority (earliest order first).
class OrderBook {
public:
    // Matches the order against the opposite side, appends the trades to `fills`,
    // and rests whatever is left. Returns the order as it is afterwards.
    Order add(Order order, std::int64_t& next_trade_id, std::vector<Trade>& fills);

    // Removes a resting order. Returns its remaining quantity, or 0 if it is not resting here.
    std::int64_t cancel(std::int64_t order_id);

    std::vector<Level> bids(std::size_t depth) const;
    std::vector<Level> asks(std::size_t depth) const;
    std::size_t resting(Side side) const { return side == Side::Buy ? bid_count_ : ask_count_; }

private:
    std::map<std::int64_t, std::deque<Order>, std::greater<>> bids_;  // highest price first
    std::map<std::int64_t, std::deque<Order>> asks_;                  // lowest price first
    std::unordered_map<std::int64_t, std::pair<Side, std::int64_t>> where_;  // resting id -> side, price
    std::size_t bid_count_ = 0;
    std::size_t ask_count_ = 0;
};

}  // namespace minix
