#!/usr/bin/env bash
# HPA demo: floods the gateway from inside the cluster, then watch it scale 1 -> 3.
#   ./scripts/load-gateway.sh [seconds=180] [parallel=20]
# Second terminal: kubectl -n minix get hpa minix-gateway -w
# Buy/sell pairs at one price on symbol LOAD, so they trade and the book stays empty.
set -euo pipefail
secs=${1:-180}
par=${2:-20}

kubectl -n minix delete pod minix-load --ignore-not-found >/dev/null
trap 'kubectl -n minix delete pod minix-load --ignore-not-found --wait=false >/dev/null' EXIT INT TERM

kubectl -n minix run minix-load --image=busybox:1.36 --restart=Never --quiet -- sh -c "
  for w in \$(seq $par); do
    (i=0; while true; do
       i=\$((i+1)); side=BUY; [ \$((i % 2)) = 0 ] && side=SELL
       wget -q -O /dev/null --header=Content-Type:application/json \
         --post-data=\"{\\\"clientOrderId\\\":\\\"load-\$w-\$i\\\",\\\"symbol\\\":\\\"LOAD\\\",\\\"side\\\":\\\"\$side\\\",\\\"price\\\":100,\\\"qty\\\":1}\" \
         http://minix-gateway:8080/api/v1/orders || true
     done) &
  done
  sleep $secs"
echo "load running for ${secs}s with ${par} parallel clients. Watch: kubectl -n minix get hpa minix-gateway -w"
if ! kubectl -n minix wait --for=jsonpath='{.status.phase}'=Succeeded pod/minix-load --timeout=$((secs + 60))s >/dev/null; then
    phase=$(kubectl -n minix get pod minix-load -o jsonpath='{.status.phase}' 2>/dev/null || echo missing)
    echo "load pod did not finish cleanly (phase: $phase)" >&2
    exit 1
fi
echo "load finished; the HPA scales back down after about a minute"
