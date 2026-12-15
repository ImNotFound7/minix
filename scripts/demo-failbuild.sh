#!/usr/bin/env bash
# Build-mail demo: push a failing engine test, then fix it.
#   ./scripts/demo-failbuild.sh          # add a failing test and push to main -> FAILED mail
#   ./scripts/demo-failbuild.sh revert   # remove it and push -> SUCCESS mail, normal deploy
# The failing build stops at "Engine tests": no image is pushed, nothing is deployed.
set -euo pipefail
cd "$(dirname "$0")/.."
test_file=app/engine/tests/demo_fail_test.cpp

git checkout -q main
git pull -q --ff-only

case "${1:-fail}" in
  fail)
    [ -e "$test_file" ] && { echo "already failing ($test_file exists)"; exit 0; }
    cat > "$test_file" <<'EOF'
// Added by scripts/demo-failbuild.sh to show the failure mail. Remove with: demo-failbuild.sh revert
#include <gtest/gtest.h>

TEST(Demo, BrokenBuild) {
    EXPECT_EQ(2 + 2, 5) << "demo: deliberately failing test";
}
EOF
    git add "$test_file"
    git commit -q -m "demo: add a deliberately failing engine test"
    ;;
  revert)
    [ -e "$test_file" ] || { echo "nothing to revert"; exit 0; }
    git rm -q "$test_file"
    git commit -q -m "demo: remove the failing engine test"
    ;;
  *) echo "usage: $0 [revert]" >&2; exit 2 ;;
esac

git push -q origin main
echo "pushed. Jenkins starts within seconds; the result mail arrives when the build ends."
