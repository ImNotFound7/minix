// Added by scripts/demo-failbuild.sh to show the failure mail. Remove with: demo-failbuild.sh revert
#include <gtest/gtest.h>

TEST(Demo, BrokenBuild) {
    EXPECT_EQ(2 + 2, 5) << "demo: deliberately failing test";
}
