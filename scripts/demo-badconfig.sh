#!/usr/bin/env bash
# Release-gate demo: push a bad engine config and watch the gate refuse it.
#   ./scripts/demo-badconfig.sh          # set engine.tickSize to 0.05 and push to main
#   ./scripts/demo-badconfig.sh revert   # put 0.01 back
# What happens: Argo CD syncs -> Rollout starts the new engine behind minix-engine-preview ->
# the trade replay gets different trades (prices round to 0.05) -> analysis Failed ->
# RolloutAborted. minix-engine keeps serving the old version the whole time.
# Watch: kubectl -n minix get rollout minix-engine -w   (or the Argo CD UI)
set -euo pipefail
cd "$(dirname "$0")/.."
values=deploy/helm/minix/values.yaml

case "${1:-bad}" in
  bad)    tick=0.05; msg="demo: engine tick size 0.05 (should be stopped by the release gate) [skip ci]" ;;
  revert) tick=0.01; msg="demo: engine tick size back to 0.01 [skip ci]" ;;
  *)      echo "usage: $0 [revert]" >&2; exit 2 ;;
esac

git checkout -q main
git pull -q --ff-only
sed -i.bak "s/^  tickSize: .*/  tickSize: \"$tick\"/" "$values" && rm -f "$values.bak"
git diff --quiet && { echo "tickSize is already $tick"; exit 0; }
git commit -q -m "$msg" "$values"
git push -q origin main
echo "pushed tickSize=$tick. Argo CD picks it up within ~30 s."
echo "watch: kubectl -n minix get rollout minix-engine -w"
