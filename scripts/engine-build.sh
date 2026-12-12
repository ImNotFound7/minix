#!/usr/bin/env bash
# Build and test the engine inside the pinned gcc image, identically on Mac, WSL and Jenkins.
# Writes GoogleTest XML to app/engine/build/test-results/ and builds the local image minix-engine:dev.
# No bind mounts, so it also works from Jenkins running in Docker.
set -euo pipefail
cd "$(dirname "$0")/.."

results=app/engine/build/test-results
rm -rf "$results"

docker build --target test-results --output "type=local,dest=$results" app/engine
docker build --tag minix-engine:dev app/engine

code=$(cat "$results/exit-code")
if [ "$code" -ne 0 ]; then
    echo "engine tests FAILED (see $results/engine-tests.xml)" >&2
    exit "$code"
fi

# The image must actually start (catches missing shared libraries in the slim runtime).
cid=$(docker run -d minix-engine:dev)
sleep 2
running=$(docker inspect -f '{{.State.Running}}' "$cid")
docker logs "$cid"
docker rm -f "$cid" >/dev/null
if [ "$running" != "true" ]; then
    echo "engine image does not start" >&2
    exit 1
fi
echo "engine tests passed; image minix-engine:dev built and starts"
