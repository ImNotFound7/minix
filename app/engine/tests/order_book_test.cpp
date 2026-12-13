#include <gtest/gtest.h>

#include "config.hpp"
#include "exchange.hpp"

using minix::Exchange;
using minix::Side;
using minix::to_units;

namespace {

minix::PlaceResult buy(Exchange& ex, const std::string& id, double price, std::int64_t qty,
                       const std::string& symbol = "MINX") {
    return ex.place(id, symbol, Side::Buy, to_units(price), qty);
}

minix::PlaceResult sell(Exchange& ex, const std::string& id, double price, std::int64_t qty,
                        const std::string& symbol = "MINX") {
    return ex.place(id, symbol, Side::Sell, to_units(price), qty);
}

}  // namespace

TEST(OrderBook, OrdersThatDoNotCrossRest) {
    Exchange ex;
    auto b = buy(ex, "b1", 10.00, 100);
    auto s = sell(ex, "s1", 10.01, 50);

    EXPECT_TRUE(b.fills.empty());
    EXPECT_TRUE(s.fills.empty());
    EXPECT_EQ(b.order.remaining, 100);
    ASSERT_EQ(ex.bids("MINX", 10).size(), 1u);
    EXPECT_EQ(ex.bids("MINX", 10)[0].price, to_units(10.00));
    EXPECT_EQ(ex.asks("MINX", 10)[0].price, to_units(10.01));
    EXPECT_EQ(ex.resting(Side::Buy), 1u);
    EXPECT_EQ(ex.resting(Side::Sell), 1u);
}

TEST(OrderBook, TradeExecutesAtRestingPrice) {
    Exchange ex;
    sell(ex, "s1", 10.00, 50);
    auto b = buy(ex, "b1", 10.50, 50);

    ASSERT_EQ(b.fills.size(), 1u);
    EXPECT_EQ(b.fills[0].price, to_units(10.00));
    EXPECT_EQ(b.fills[0].qty, 50);
    EXPECT_EQ(b.fills[0].buy_client_order_id, "b1");
    EXPECT_EQ(b.fills[0].sell_client_order_id, "s1");
    EXPECT_EQ(b.order.remaining, 0);
    EXPECT_TRUE(ex.asks("MINX", 10).empty());
    EXPECT_TRUE(ex.bids("MINX", 10).empty());
}

TEST(OrderBook, BetterPriceFillsFirstThenEarlierOrder) {
    Exchange ex;
    sell(ex, "A", 10.00, 10);
    sell(ex, "B", 10.00, 10);
    sell(ex, "C", 9.90, 10);  // best price, although it arrived last

    auto b = buy(ex, "b1", 10.00, 25);

    ASSERT_EQ(b.fills.size(), 3u);
    EXPECT_EQ(b.fills[0].sell_client_order_id, "C");
    EXPECT_EQ(b.fills[0].price, to_units(9.90));
    EXPECT_EQ(b.fills[1].sell_client_order_id, "A");  // same price as B, but earlier
    EXPECT_EQ(b.fills[1].qty, 10);
    EXPECT_EQ(b.fills[2].sell_client_order_id, "B");
    EXPECT_EQ(b.fills[2].qty, 5);

    auto asks = ex.asks("MINX", 10);
    ASSERT_EQ(asks.size(), 1u);
    EXPECT_EQ(asks[0].qty, 5);  // B keeps its remaining 5
}

TEST(OrderBook, SellTakesHighestBidFirst) {
    Exchange ex;
    buy(ex, "low", 10.00, 10);
    buy(ex, "high", 10.50, 10);

    auto s = sell(ex, "s1", 10.00, 15);

    ASSERT_EQ(s.fills.size(), 2u);
    EXPECT_EQ(s.fills[0].buy_client_order_id, "high");
    EXPECT_EQ(s.fills[0].price, to_units(10.50));
    EXPECT_EQ(s.fills[1].buy_client_order_id, "low");
    EXPECT_EQ(s.fills[1].qty, 5);
}

TEST(OrderBook, PartialFillRestsTheRemainder) {
    Exchange ex;
    sell(ex, "s1", 10.00, 30);
    auto b = buy(ex, "b1", 10.00, 100);

    ASSERT_EQ(b.fills.size(), 1u);
    EXPECT_EQ(b.fills[0].qty, 30);
    EXPECT_EQ(b.order.remaining, 70);
    auto bids = ex.bids("MINX", 10);
    ASSERT_EQ(bids.size(), 1u);
    EXPECT_EQ(bids[0].qty, 70);
    EXPECT_EQ(bids[0].orders, 1);
}

TEST(OrderBook, SweepsSeveralPriceLevels) {
    Exchange ex;
    sell(ex, "s10", 10.00, 10);
    sell(ex, "s11", 11.00, 10);
    sell(ex, "s12", 12.00, 10);

    auto b = buy(ex, "b1", 11.50, 25);

    ASSERT_EQ(b.fills.size(), 2u);
    EXPECT_EQ(b.fills[0].price, to_units(10.00));
    EXPECT_EQ(b.fills[1].price, to_units(11.00));
    EXPECT_EQ(b.order.remaining, 5);
    EXPECT_EQ(ex.bids("MINX", 10)[0].price, to_units(11.50));  // remainder rests at its limit
    EXPECT_EQ(ex.asks("MINX", 10)[0].price, to_units(12.00));
}

TEST(OrderBook, CancelRemovesRemainingQuantity) {
    Exchange ex;
    auto s = sell(ex, "s1", 10.00, 40);
    buy(ex, "b1", 10.00, 15);

    auto cancelled = ex.cancel(s.order.id);

    ASSERT_TRUE(cancelled.has_value());
    EXPECT_EQ(cancelled->cancelled_qty, 25);
    EXPECT_TRUE(ex.asks("MINX", 10).empty());
    EXPECT_EQ(ex.resting(Side::Sell), 0u);
}

TEST(OrderBook, CannotCancelTwiceOrCancelFilledOrUnknown) {
    Exchange ex;
    auto resting = sell(ex, "s1", 10.00, 10);
    auto filled = sell(ex, "s2", 9.00, 10);
    buy(ex, "b1", 9.00, 10);  // fills s2 completely

    EXPECT_TRUE(ex.cancel(resting.order.id).has_value());
    EXPECT_FALSE(ex.cancel(resting.order.id).has_value());
    EXPECT_FALSE(ex.cancel(filled.order.id).has_value());
    EXPECT_FALSE(ex.cancel(9999).has_value());
}

TEST(OrderBook, CancelledOrderNeverTrades) {
    Exchange ex;
    auto s = sell(ex, "s1", 10.00, 10);
    ex.cancel(s.order.id);

    auto b = buy(ex, "b1", 10.00, 10);

    EXPECT_TRUE(b.fills.empty());
}

TEST(OrderBook, SymbolsAreIndependent) {
    Exchange ex;
    sell(ex, "s1", 10.00, 10, "MINX");
    auto b = buy(ex, "b1", 10.00, 10, "VAL-abc");

    EXPECT_TRUE(b.fills.empty());
    EXPECT_EQ(ex.asks("MINX", 10).size(), 1u);
    EXPECT_EQ(ex.bids("VAL-abc", 10).size(), 1u);
    EXPECT_TRUE(ex.trades("MINX", 0).empty());
}

TEST(OrderBook, TradeLogIsOldestFirstAndLimitKeepsNewest) {
    Exchange ex;
    sell(ex, "s1", 10.00, 30);
    buy(ex, "b1", 10.00, 10);
    buy(ex, "b2", 10.00, 10);
    buy(ex, "b3", 10.00, 10);

    auto all = ex.trades("MINX", 0);
    ASSERT_EQ(all.size(), 3u);
    EXPECT_EQ(all[0].buy_client_order_id, "b1");
    EXPECT_EQ(all[2].buy_client_order_id, "b3");
    EXPECT_LT(all[0].id, all[1].id);

    auto last_two = ex.trades("MINX", 2);
    ASSERT_EQ(last_two.size(), 2u);
    EXPECT_EQ(last_two[0].buy_client_order_id, "b2");
    EXPECT_EQ(last_two[1].buy_client_order_id, "b3");
}

TEST(OrderBook, DepthLimitsLevelsReturned) {
    Exchange ex;
    for (int i = 0; i < 5; ++i) {
        buy(ex, "b" + std::to_string(i), 10.00 + i, 1);
    }
    auto top = ex.bids("MINX", 2);
    ASSERT_EQ(top.size(), 2u);
    EXPECT_EQ(top[0].price, to_units(14.00));
    EXPECT_EQ(top[1].price, to_units(13.00));
}
