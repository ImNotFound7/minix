#include <gtest/gtest.h>

#include "metrics.hpp"

TEST(Metrics, RendersCountersInPrometheusFormat) {
    minix::Metrics m;
    m.buy_accepted += 2;
    m.trades += 1;

    const std::string text = m.render(3, 4);

    EXPECT_NE(text.find("# TYPE minix_orders_total counter"), std::string::npos);
    EXPECT_NE(text.find("minix_orders_total{side=\"buy\",result=\"accepted\"} 2\n"), std::string::npos);
    EXPECT_NE(text.find("minix_orders_total{side=\"sell\",result=\"rejected\"} 0\n"), std::string::npos);
    EXPECT_NE(text.find("minix_trades_total 1\n"), std::string::npos);
    EXPECT_NE(text.find("minix_book_depth{side=\"bid\"} 3\n"), std::string::npos);
    EXPECT_NE(text.find("minix_book_depth{side=\"ask\"} 4\n"), std::string::npos);
}

TEST(Metrics, HistogramBucketsAreCumulative) {
    minix::LatencyHistogram h;
    h.observe(0.0001);  // <= 0.0005
    h.observe(0.003);   // <= 0.005
    h.observe(0.08);    // <= 0.1
    h.observe(1.0);     // +Inf only

    const std::string text = h.render("x");

    EXPECT_NE(text.find("x_bucket{le=\"0.0005\"} 1\n"), std::string::npos);
    EXPECT_NE(text.find("x_bucket{le=\"0.0025\"} 1\n"), std::string::npos);
    EXPECT_NE(text.find("x_bucket{le=\"0.005\"} 2\n"), std::string::npos);
    EXPECT_NE(text.find("x_bucket{le=\"0.1\"} 3\n"), std::string::npos);
    EXPECT_NE(text.find("x_bucket{le=\"0.25\"} 3\n"), std::string::npos);
    EXPECT_NE(text.find("x_bucket{le=\"+Inf\"} 4\n"), std::string::npos);
    EXPECT_NE(text.find("x_count 4\n"), std::string::npos);
    EXPECT_NE(text.find("x_sum 1.083100000\n"), std::string::npos);
}
