#!/usr/bin/env bash
# Forward MiniX services to localhost (ports from README). Ctrl-C stops all.
# Each forward restarts by itself, and a watchdog reconnects it if it hangs
# after a release replaces the pod behind it.
set -uo pipefail

forward() {  # namespace service local:remote
    local ns=$1 svc=$2 ports=$3
    if ! kubectl -n "$ns" get svc "$svc" >/dev/null 2>&1; then
        echo "skip  $ns/$svc (not deployed yet)"
        return
    fi
    local port=${ports%%:*} scheme=http
    [ "${ports##*:}" = 443 ] && scheme=https
    echo "      $ns/$svc -> $scheme://localhost:$port"
    while true; do
        kubectl -n "$ns" port-forward "svc/$svc" "$ports" >/dev/null 2>&1 &
        local pf=$!
        sleep 3
        # Watchdog: when its pod is replaced, kubectl can hang without exiting.
        # Any HTTP status means the tunnel works; 000 means it is dead, so kill it.
        while kill -0 "$pf" 2>/dev/null; do
            if [ "$(curl -sk -m 3 -o /dev/null -w '%{http_code}' "$scheme://localhost:$port/")" = 000 ]; then
                echo "      $ns/$svc stopped answering, reconnecting"
                kill -9 "$pf" 2>/dev/null
                break
            fi
            sleep 5
        done
        wait "$pf" 2>/dev/null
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
