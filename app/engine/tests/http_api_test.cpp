// Engine HTTP API tests against a real server started in-process (docs/interfaces.md, section 1).
// These go through the same register_routes() as production, so they also catch bugs in the
// route lambdas themselves (a dangling capture of the tick size once broke rounding only here).
#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <thread>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "api.hpp"
#include "config.hpp"
#include "exchange.hpp"
#include "metrics.hpp"

namespace {

using nlohmann::json;

class EngineServer {
public:
    explicit EngineServer(double tick) {
        minix::register_routes(server_, exchange_, metrics_, minix::to_units(tick));
        port_ = server_.bind_to_any_port("127.0.0.1");
        thread_ = std::thread([this] { server_.listen_after_bind(); });
        server_.wait_until_ready();
        client_ = std::make_unique<httplib::Client>("127.0.0.1", port_);
    }
    ~EngineServer() {
        server_.stop();
        thread_.join();
    }

    httplib::Client& http() { return *client_; }

    json order(const std::string& id, const std::string& side, double price, long qty, int* status = nullptr,
               const std::string& symbol = "MINX") {
        json body = {{"clientOrderId", id}, {"symbol", symbol}, {"side", side}, {"price", price}, {"qty", qty}};
        auto res = client_->Post("/orders", body.dump(), "application/json");
        if (status) *status = res->status;
        return json::parse(res->body);
    }

private:
    minix::Exchange exchange_;
    minix::Metrics metrics_;
    httplib::Server server_;
    std::thread thread_;
    std::unique_ptr<httplib::Client> client_;
    int port_ = 0;
};

TEST(HttpApi, HealthEndpointsAreUp) {
    EngineServer e(0.01);
    EXPECT_EQ(e.http().Get("/health/live")->status, 200);
    EXPECT_EQ(e.http().Get("/health/ready")->status, 200);
}

TEST(HttpApi, PriceIsRoundedHalfUpToTheTick) {
    EngineServer e(0.01);
    EXPECT_DOUBLE_EQ(e.order("a", "BUY", 101.253, 1)["price"].get<double>(), 101.25);
    EXPECT_DOUBLE_EQ(e.order("b", "BUY", 101.255, 1)["price"].get<double>(), 101.26);
}

TEST(HttpApi, CustomTickSizeIsUsedByTheRoute) {
    EngineServer e(0.05);
    EXPECT_DOUBLE_EQ(e.order("a", "BUY", 101.27, 1)["price"].get<double>(), 101.25);
    EXPECT_DOUBLE_EQ(e.order("b", "BUY", 101.28, 1)["price"].get<double>(), 101.30);
}

TEST(HttpApi, CrossingOrderFillsAtTheRestingPrice) {
    EngineServer e(0.01);
    e.order("s1", "SELL", 101.20, 60);
    json o = e.order("b1", "BUY", 101.25, 100);
    EXPECT_EQ(o["status"], "OPEN");
    EXPECT_EQ(o["remaining"], 40);
    ASSERT_EQ(o["fills"].size(), 1u);
    EXPECT_DOUBLE_EQ(o["fills"][0]["price"].get<double>(), 101.20);
    EXPECT_EQ(o["fills"][0]["sellClientOrderId"], "s1");
}

TEST(HttpApi, InvalidOrdersGet400AndNeverReachTheBook) {
    EngineServer e(0.01);
    int status = 0;
    EXPECT_EQ(e.order("a", "HOLD", 100, 1, &status)["error"], "side must be BUY or SELL");
    EXPECT_EQ(status, 400);
    e.order("b", "BUY", 100, 0, &status);
    EXPECT_EQ(status, 400);
    e.order("c", "BUY", -1, 1, &status);
    EXPECT_EQ(status, 400);
    e.order("d", "BUY", 100, 1, &status, "bad symbol");
    EXPECT_EQ(status, 400);
    EXPECT_EQ(e.http().Post("/orders", "nope", "application/json")->status, 400);

    json book = json::parse(e.http().Get("/book/MINX")->body);
    EXPECT_TRUE(book["bids"].empty());
}

TEST(HttpApi, CancelRemovesTheRemainderAndSecondCancelIs404) {
    EngineServer e(0.01);
    long id = e.order("a", "BUY", 100, 10)["orderId"];
    auto res = e.http().Delete("/orders/" + std::to_string(id));
    ASSERT_EQ(res->status, 200);
    EXPECT_EQ(json::parse(res->body)["cancelledQty"], 10);
    EXPECT_EQ(e.http().Delete("/orders/" + std::to_string(id))->status, 404);
    EXPECT_EQ(e.http().Delete("/orders/999")->status, 404);
}

TEST(HttpApi, BookIsSortedBestPriceFirst) {
    EngineServer e(0.01);
    e.order("b1", "BUY", 99, 1);
    e.order("b2", "BUY", 100, 1);
    e.order("s1", "SELL", 102, 1);
    e.order("s2", "SELL", 101, 1);
    json book = json::parse(e.http().Get("/book/MINX?depth=10")->body);
    EXPECT_DOUBLE_EQ(book["bids"][0]["price"].get<double>(), 100);
    EXPECT_DOUBLE_EQ(book["asks"][0]["price"].get<double>(), 101);
    EXPECT_EQ(e.http().Get("/book/MINX?depth=0")->status, 400);
}

TEST(HttpApi, TradesWithLimitReturnTheNewestOldestFirst) {
    EngineServer e(0.01);
    for (int i = 0; i < 3; ++i) {
        e.order("s" + std::to_string(i), "SELL", 100, 1);
        e.order("b" + std::to_string(i), "BUY", 100, 1);
    }
    json t = json::parse(e.http().Get("/trades?symbol=MINX&limit=2")->body);
    ASSERT_EQ(t["trades"].size(), 2u);
    EXPECT_EQ(t["trades"][0]["tradeId"], 2);
    EXPECT_EQ(t["trades"][1]["tradeId"], 3);
    EXPECT_EQ(e.http().Get("/trades")->status, 400);
}

TEST(HttpApi, MetricsCountOrdersTradesAndLatency) {
    EngineServer e(0.01);
    e.order("s", "SELL", 100, 1);
    e.order("b", "BUY", 100, 1);
    e.order("x", "HOLD", 100, 1);
    std::string m = e.http().Get("/metrics")->body;
    EXPECT_NE(m.find("minix_orders_total{side=\"buy\",result=\"accepted\"} 1"), std::string::npos);
    EXPECT_NE(m.find("minix_trades_total 1"), std::string::npos);
    EXPECT_NE(m.find("minix_order_latency_seconds_count 3"), std::string::npos);
}

}  // namespace
