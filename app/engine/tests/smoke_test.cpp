#include <gtest/gtest.h>

#include "metrics.hpp"

TEST(Metrics, RendersCountersInPrometheusFormat) {
    minix::Metrics m;
    m.buy_accepted += 2;
    m.trades += 1;

    const std::string text = m.render();

    EXPECT_NE(text.find("# TYPE minix_orders_total counter"), std::string::npos);
    EXPECT_NE(text.find("minix_orders_total{side=\"buy\",result=\"accepted\"} 2\n"), std::string::npos);
    EXPECT_NE(text.find("minix_orders_total{side=\"sell\",result=\"rejected\"} 0\n"), std::string::npos);
    EXPECT_NE(text.find("minix_trades_total 1\n"), std::string::npos);
}
