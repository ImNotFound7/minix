#include "order_book.hpp"

#include <algorithm>

namespace minix {

namespace {

// Fills `incoming` against the best levels of `opposite` while the price crosses.
template <typename Book, typename Crosses>
void match(Book& opposite, Order& incoming, Crosses crosses, std::int64_t& next_trade_id,
           std::vector<Trade>& fills,
           std::unordered_map<std::int64_t, std::pair<Side, std::int64_t>>& where,
           std::size_t& opposite_count) {
    while (incoming.remaining > 0 && !opposite.empty()) {
        auto level = opposite.begin();  // best price
        if (!crosses(level->first)) {
            break;
        }
        auto& queue = level->second;
        Order& resting = queue.front();  // earliest order at that price
        const std::int64_t qty = std::min(incoming.remaining, resting.remaining);
        const bool incoming_buys = incoming.side == Side::Buy;
        const Order& buy = incoming_buys ? incoming : resting;
        const Order& sell = incoming_buys ? resting : incoming;

        fills.push_back(Trade{next_trade_id++, incoming.symbol, buy.id, sell.id,
                              buy.client_order_id, sell.client_order_id, resting.price, qty});
        incoming.remaining -= qty;
        resting.remaining -= qty;

        if (resting.remaining == 0) {
            where.erase(resting.id);
            --opposite_count;
            queue.pop_front();
        }
        if (queue.empty()) {
            opposite.erase(level);
        }
    }
}

template <typename Book>
std::vector<Level> top_levels(const Book& book, std::size_t depth) {
    std::vector<Level> levels;
    for (auto it = book.begin(); it != book.end() && levels.size() < depth; ++it) {
        Level level{it->first, 0, static_cast<std::int64_t>(it->second.size())};
        for (const Order& order : it->second) {
            level.qty += order.remaining;
        }
        levels.push_back(level);
    }
    return levels;
}

// ponytail: linear scan inside one price level; fine for a demo book, index by
// iterator if levels ever hold thousands of orders.
template <typename Book>
std::int64_t remove_resting(Book& book, std::int64_t price, std::int64_t order_id, std::size_t& count) {
    auto level = book.find(price);
    auto& queue = level->second;
    auto it = std::find_if(queue.begin(), queue.end(),
                           [order_id](const Order& o) { return o.id == order_id; });
    const std::int64_t qty = it->remaining;
    queue.erase(it);
    if (queue.empty()) {
        book.erase(level);
    }
    --count;
    return qty;
}

}  // namespace

Order OrderBook::add(Order order, std::int64_t& next_trade_id, std::vector<Trade>& fills) {
    const std::int64_t limit = order.price;
    if (order.side == Side::Buy) {
        // A buy takes sells priced at or below its limit.
        match(asks_, order, [limit](std::int64_t p) { return p <= limit; }, next_trade_id, fills,
              where_, ask_count_);
        if (order.remaining > 0) {
            bids_[order.price].push_back(order);
            where_[order.id] = {Side::Buy, order.price};
            ++bid_count_;
        }
    } else {
        // A sell takes buys priced at or above its limit.
        match(bids_, order, [limit](std::int64_t p) { return p >= limit; }, next_trade_id, fills,
              where_, bid_count_);
        if (order.remaining > 0) {
            asks_[order.price].push_back(order);
            where_[order.id] = {Side::Sell, order.price};
            ++ask_count_;
        }
    }
    return order;
}

std::int64_t OrderBook::cancel(std::int64_t order_id) {
    auto found = where_.find(order_id);
    if (found == where_.end()) {
        return 0;
    }
    const auto [side, price] = found->second;
    where_.erase(found);
    return side == Side::Buy ? remove_resting(bids_, price, order_id, bid_count_)
                             : remove_resting(asks_, price, order_id, ask_count_);
}

std::vector<Level> OrderBook::bids(std::size_t depth) const { return top_levels(bids_, depth); }
std::vector<Level> OrderBook::asks(std::size_t depth) const { return top_levels(asks_, depth); }

}  // namespace minix
