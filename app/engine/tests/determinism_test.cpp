#include <gtest/gtest.h>

#include <random>
#include <vector>

#include "exchange.hpp"

using minix::Exchange;
using minix::Side;

namespace {

struct Op {
    bool cancel = false;
    std::size_t cancel_index = 0;  // index into earlier placed orders
    Side side = Side::Buy;
    std::int64_t price = 0;
    std::int64_t qty = 0;
};

// A seeded stream around 100.00 with tick 0.01. Uses raw mt19937_64 output (its sequence is fixed
// by the C++ standard) rather than distributions, whose results differ between standard libraries.
std::vector<Op> generate(std::size_t count) {
    std::mt19937_64 rng(42);
    std::vector<Op> ops;
    std::size_t placed = 0;
    for (std::size_t i = 0; i < count; ++i) {
        Op op;
        if (placed > 0 && rng() % 10 == 0) {
            op.cancel = true;
            op.cancel_index = rng() % placed;
        } else {
            op.side = rng() % 2 == 0 ? Side::Buy : Side::Sell;
            op.price = 1000000 + (static_cast<std::int64_t>(rng() % 41) - 20) * 100;
            op.qty = 1 + static_cast<std::int64_t>(rng() % 100);
            ++placed;
        }
        ops.push_back(op);
    }
    return ops;
}

struct Outcome {
    std::vector<minix::Trade> trades;
    std::int64_t placed_qty = 0;
    std::int64_t cancelled_qty = 0;
};

Outcome replay(Exchange& ex, const std::vector<Op>& ops) {
    Outcome run;
    std::vector<std::int64_t> ids;
    for (const Op& op : ops) {
        if (op.cancel) {
            if (auto c = ex.cancel(ids[op.cancel_index])) {
                run.cancelled_qty += c->cancelled_qty;
            }
        } else {
            auto r = ex.place("c" + std::to_string(ids.size()), "DET", op.side, op.price, op.qty);
            ids.push_back(r.order.id);
            run.placed_qty += op.qty;
        }
        // The book must never be left crossed.
        auto bids = ex.bids("DET", 1);
        auto asks = ex.asks("DET", 1);
        if (!bids.empty() && !asks.empty()) {
            EXPECT_LT(bids[0].price, asks[0].price);
        }
    }
    run.trades = ex.trades("DET", 0);
    return run;
}

std::int64_t resting_qty(const Exchange& ex) {
    std::int64_t total = 0;
    for (const auto& l : ex.bids("DET", 100000)) total += l.qty;
    for (const auto& l : ex.asks("DET", 100000)) total += l.qty;
    return total;
}

}  // namespace

TEST(Determinism, SameInputGivesSameTrades) {
    const auto ops = generate(5000);
    Exchange first;
    Exchange second;

    const Outcome a = replay(first, ops);
    const Outcome b = replay(second, ops);

    ASSERT_GT(a.trades.size(), 100u);  // the stream really trades
    EXPECT_EQ(a.trades, b.trades);
}

TEST(Determinism, QuantityIsConserved) {
    // Every unit placed is either traded (counted on both sides), still resting, or cancelled.
    const auto ops = generate(5000);
    Exchange ex;
    const Outcome run = replay(ex, ops);

    std::int64_t traded = 0;
    for (const auto& t : run.trades) traded += t.qty;

    EXPECT_EQ(run.placed_qty, 2 * traded + resting_qty(ex) + run.cancelled_qty);
}
