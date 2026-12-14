#!/usr/bin/env bash
# Forward MiniX services to localhost (ports from README). Ctrl-C stops all.
# Each forward restarts by itself, because a release replaces the pods behind it.
set -uo pipefail

forward() {  # namespace service local:remote
    local ns=$1 svc=$2 ports=$3
    if ! kubectl -n "$ns" get svc "$svc" >/dev/null 2>&1; then
        echo "skip  $ns/$svc (not deployed yet)"
        return
    fi
    echo "      $ns/$svc -> http://localhost:${ports%%:*}"
    while true; do
        kubectl -n "$ns" port-forward "svc/$svc" "$ports" >/dev/null 2>&1
        sleep 1
    done &
}

trap 'kill 0' EXIT INT TERM
forward minix      minix-gateway                    8080:8080
forward minix      minix-engine                     8081:8081
forward minix      minix-web                        8082:80
forward monitoring kube-prometheus-stack-grafana    3000:80
forward argocd     argocd-server                    8443:443
wait
