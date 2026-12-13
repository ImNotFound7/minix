#include "exchange.hpp"

namespace minix {

PlaceResult Exchange::place(const std::string& client_order_id, const std::string& symbol, Side side,
                            std::int64_t price, std::int64_t qty) {
    std::lock_guard<std::mutex> lock(mutex_);
    Order order{next_order_id_++, client_order_id, symbol, side, price, qty, qty};

    PlaceResult result;
    result.order = books_[symbol].add(order, next_trade_id_, result.fills);

    auto& log = trades_[symbol];
    log.insert(log.end(), result.fills.begin(), result.fills.end());
    return result;
}

std::optional<CancelResult> Exchange::cancel(std::int64_t order_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    // Only a handful of symbols exist, so asking each book is simpler than keeping an index.
    for (auto& [symbol, book] : books_) {
        const std::int64_t qty = book.cancel(order_id);
        if (qty > 0) {
            return CancelResult{order_id, qty};
        }
    }
    return std::nullopt;
}

std::vector<Level> Exchange::bids(const std::string& symbol, std::size_t depth) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = books_.find(symbol);
    return it == books_.end() ? std::vector<Level>{} : it->second.bids(depth);
}

std::vector<Level> Exchange::asks(const std::string& symbol, std::size_t depth) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = books_.find(symbol);
    return it == books_.end() ? std::vector<Level>{} : it->second.asks(depth);
}

std::vector<Trade> Exchange::trades(const std::string& symbol, std::size_t limit) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = trades_.find(symbol);
    if (it == trades_.end()) {
        return {};
    }
    const auto& log = it->second;
    const std::size_t skip = (limit == 0 || limit >= log.size()) ? 0 : log.size() - limit;
    return std::vector<Trade>(log.begin() + static_cast<std::ptrdiff_t>(skip), log.end());
}

std::size_t Exchange::resting(Side side) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::size_t total = 0;
    for (const auto& [symbol, book] : books_) {
        total += book.resting(side);
    }
    return total;
}

}  // namespace minix
