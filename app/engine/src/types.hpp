#pragma once

#include <cstdint>
#include <string>

namespace minix {

enum class Side { Buy, Sell };

// Prices are integers in price units (1 unit = 0.0001), already rounded to the tick.
// Integers keep matching exact: no floating-point comparisons in the book.
struct Order {
    std::int64_t id = 0;  // engine sequence number: lower id = earlier order
    std::string client_order_id;
    std::string symbol;
    Side side = Side::Buy;
    std::int64_t price = 0;
    std::int64_t qty = 0;
    std::int64_t remaining = 0;
};

struct Trade {
    std::int64_t id = 0;
    std::string symbol;
    std::int64_t buy_order_id = 0;
    std::int64_t sell_order_id = 0;
    std::string buy_client_order_id;
    std::string sell_client_order_id;
    std::int64_t price = 0;  // always the resting order's price
    std::int64_t qty = 0;
};

inline bool operator==(const Trade& a, const Trade& b) {
    return a.id == b.id && a.symbol == b.symbol && a.buy_order_id == b.buy_order_id &&
           a.sell_order_id == b.sell_order_id && a.buy_client_order_id == b.buy_client_order_id &&
           a.sell_client_order_id == b.sell_client_order_id && a.price == b.price && a.qty == b.qty;
}

}  // namespace minix
