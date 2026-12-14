#include "api.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "config.hpp"
#include "log.hpp"

namespace minix {

namespace {

using nlohmann::json;

constexpr std::int64_t kMaxQty = 1000000;
constexpr double kMaxPrice = 1e9;
constexpr std::size_t kDefaultDepth = 10;
constexpr std::size_t kMaxDepth = 1000;

const char* side_name(Side side) { return side == Side::Buy ? "BUY" : "SELL"; }

json trade_json(const Trade& t) {
    return {{"tradeId", t.id},
            {"symbol", t.symbol},
            {"buyOrderId", t.buy_order_id},
            {"sellOrderId", t.sell_order_id},
            {"buyClientOrderId", t.buy_client_order_id},
            {"sellClientOrderId", t.sell_client_order_id},
            {"price", from_units(t.price)},
            {"qty", t.qty}};
}

json levels_json(const std::vector<Level>& levels) {
    json out = json::array();
    for (const Level& l : levels) {
        out.push_back({{"price", from_units(l.price)}, {"qty", l.qty}, {"orders", l.orders}});
    }
    return out;
}

void reply(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json");
}

void fail(httplib::Response& res, int status, const std::string& message) {
    reply(res, status, {{"error", message}});
}

bool valid_symbol(const std::string& s) {
    if (s.empty() || s.size() > 32) {
        return false;
    }
    for (char c : s) {
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-')) {
            return false;
        }
    }
    return true;
}

// Parses a positive integer query parameter; nullopt if present but invalid.
std::optional<std::size_t> size_param(const httplib::Request& req, const char* name, std::size_t fallback,
                                      std::size_t max) {
    if (!req.has_param(name)) {
        return fallback;
    }
    const std::string text = req.get_param_value(name);
    char* end = nullptr;
    const long long value = std::strtoll(text.c_str(), &end, 10);
    if (text.empty() || *end != '\0' || value < 1 || static_cast<unsigned long long>(value) > max) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(value);
}

void place_order(const httplib::Request& req, httplib::Response& res, Exchange& exchange, Metrics& metrics,
                 std::int64_t tick) {
    const json body = json::parse(req.body, nullptr, false);
    if (body.is_discarded() || !body.is_object()) {
        log_event("WARN", "order_rejected", {{"reason", "body must be a JSON object"}});
        return fail(res, 400, "body must be a JSON object");
    }

    const auto side_it = body.find("side");
    if (side_it == body.end() || !side_it->is_string() || (*side_it != "BUY" && *side_it != "SELL")) {
        log_event("WARN", "order_rejected", {{"reason", "side must be BUY or SELL"}});
        return fail(res, 400, "side must be BUY or SELL");
    }
    const Side side = *side_it == "BUY" ? Side::Buy : Side::Sell;

    const auto reject = [&](const std::string& message) {
        (side == Side::Buy ? metrics.buy_rejected : metrics.sell_rejected).fetch_add(1);
        log_event("WARN", "order_rejected", {{"side", side_name(side)}, {"reason", message}});
        fail(res, 400, message);
    };

    const auto client_it = body.find("clientOrderId");
    if (client_it == body.end() || !client_it->is_string() || client_it->get<std::string>().empty() ||
        client_it->get<std::string>().size() > 64) {
        return reject("clientOrderId must be a string of 1-64 characters");
    }
    const auto symbol_it = body.find("symbol");
    if (symbol_it == body.end() || !symbol_it->is_string() || !valid_symbol(symbol_it->get<std::string>())) {
        return reject("symbol must be 1-32 characters of A-Z, 0-9 or -");
    }
    const auto price_it = body.find("price");
    if (price_it == body.end() || !price_it->is_number()) {
        return reject("price must be a number");
    }
    const double raw_price = price_it->get<double>();
    if (!std::isfinite(raw_price) || raw_price <= 0 || raw_price > kMaxPrice) {
        return reject("price must be greater than 0");
    }
    const std::int64_t price = round_to_tick(to_units(raw_price), tick);
    if (price <= 0) {
        return reject("price rounds to zero at this tick size");
    }
    const auto qty_it = body.find("qty");
    if (qty_it == body.end() || !qty_it->is_number_integer() || qty_it->get<std::int64_t>() < 1 ||
        qty_it->get<std::int64_t>() > kMaxQty) {
        return reject("qty must be an integer from 1 to 1000000");
    }

    const PlaceResult result = exchange.place(client_it->get<std::string>(), symbol_it->get<std::string>(), side,
                                              price, qty_it->get<std::int64_t>());
    (side == Side::Buy ? metrics.buy_accepted : metrics.sell_accepted).fetch_add(1);
    metrics.trades.fetch_add(result.fills.size());

    const Order& o = result.order;
    json fills = json::array();
    for (const Trade& t : result.fills) {
        fills.push_back(trade_json(t));
        log_event("INFO", "trade",
                  {{"trade_id", t.id}, {"symbol", t.symbol}, {"price", from_units(t.price)}, {"qty", t.qty},
                   {"buy_order_id", t.buy_order_id}, {"sell_order_id", t.sell_order_id}});
    }
    log_event("INFO", "order_accepted",
              {{"order_id", o.id}, {"client_order_id", o.client_order_id}, {"symbol", o.symbol},
               {"side", side_name(o.side)}, {"price", from_units(o.price)}, {"qty", o.qty},
               {"remaining", o.remaining}, {"status", o.remaining == 0 ? "FILLED" : "OPEN"},
               {"fills", result.fills.size()}});
    reply(res, 200,
          {{"orderId", o.id},
           {"clientOrderId", o.client_order_id},
           {"symbol", o.symbol},
           {"side", side_name(o.side)},
           {"price", from_units(o.price)},
           {"qty", o.qty},
           {"remaining", o.remaining},
           {"status", o.remaining == 0 ? "FILLED" : "OPEN"},
           {"fills", fills}});
}

}  // namespace

void register_routes(httplib::Server& server, Exchange& exchange, Metrics& metrics, std::int64_t tick) {
    const auto up = [](const httplib::Request&, httplib::Response& res) {
        res.set_content(R"({"status":"UP"})", "application/json");
    };
    server.Get("/health/live", up);
    server.Get("/health/ready", up);

    server.Get("/metrics", [&](const httplib::Request&, httplib::Response& res) {
        res.set_content(metrics.render(exchange.resting(Side::Buy), exchange.resting(Side::Sell)),
                        "text/plain; version=0.0.4");
    });

    // `tick` is captured by value: this function returns long before requests arrive.
    server.Post("/orders", [&exchange, &metrics, tick](const httplib::Request& req, httplib::Response& res) {
        const auto start = std::chrono::steady_clock::now();  // for the latency metric only
        place_order(req, res, exchange, metrics, tick);
        const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
        metrics.latency.observe(took.count());
    });

    server.Delete(R"(/orders/(\d{1,18}))", [&](const httplib::Request& req, httplib::Response& res) {
        const auto result = exchange.cancel(std::stoll(req.matches[1].str()));
        if (!result) {
            log_event("WARN", "cancel_rejected", {{"order_id", std::stoll(req.matches[1].str())}});
            return fail(res, 404, "order not found, already filled or already cancelled");
        }
        log_event("INFO", "order_cancelled", {{"order_id", result->order_id}, {"cancelled_qty", result->cancelled_qty}});
        reply(res, 200, {{"orderId", result->order_id}, {"status", "CANCELLED"}, {"cancelledQty", result->cancelled_qty}});
    });

    server.Get(R"(/book/([A-Z0-9-]{1,32}))", [&](const httplib::Request& req, httplib::Response& res) {
        const auto depth = size_param(req, "depth", kDefaultDepth, kMaxDepth);
        if (!depth) {
            return fail(res, 400, "depth must be an integer from 1 to 1000");
        }
        const std::string symbol = req.matches[1].str();
        reply(res, 200,
              {{"symbol", symbol},
               {"bids", levels_json(exchange.bids(symbol, *depth))},
               {"asks", levels_json(exchange.asks(symbol, *depth))}});
    });

    server.Get("/trades", [&](const httplib::Request& req, httplib::Response& res) {
        const std::string symbol = req.get_param_value("symbol");
        if (!valid_symbol(symbol)) {
            return fail(res, 400, "symbol query parameter is required");
        }
        const auto limit = size_param(req, "limit", 0, static_cast<std::size_t>(-1));
        if (!limit) {
            return fail(res, 400, "limit must be a positive integer");
        }
        json trades = json::array();
        for (const Trade& t : exchange.trades(symbol, *limit)) {
            trades.push_back(trade_json(t));
        }
        reply(res, 200, {{"symbol", symbol}, {"trades", trades}});
    });
}

}  // namespace minix
