#!/usr/bin/env bash
# Expose local Jenkins (port 8090) to GitHub and point the repo's push webhook at it.
# The quick-tunnel URL changes on every start, so this updates the webhook each time.
# HTTP/2 instead of QUIC: campus networks often block UDP.
# Needs: cloudflared, gh logged in as a repo admin. Ctrl-C stops the tunnel.
set -euo pipefail
repo=${REPO:-ImNotFound7/minix}
log=$(mktemp)

cloudflared tunnel --no-autoupdate --protocol http2 --url http://localhost:8090 >"$log" 2>&1 &
pid=$!
trap 'kill $pid 2>/dev/null; rm -f "$log"' EXIT INT TERM

url=
for _ in $(seq 1 60); do   # wait for the URL and a live edge connection
    url=$(grep -oE 'https://[a-z0-9-]+\.trycloudflare\.com' "$log" | head -1 || true)
    [ -n "$url" ] && grep -q 'Registered tunnel connection' "$log" && break
    url=
    sleep 1
done
[ -n "$url" ] || { echo "tunnel did not start:"; cat "$log"; exit 1; }
hook="$url/github-webhook/"

id=$(gh api "repos/$repo/hooks" --jq '[.[] | select(.config.url | test("trycloudflare.com/github-webhook/"))][0].id // empty')
if [ -n "$id" ]; then
    gh api -X PATCH "repos/$repo/hooks/$id" -f "config[url]=$hook" -f 'config[content_type]=json' >/dev/null
else
    gh api "repos/$repo/hooks" -f name=web -F active=true -f 'events[]=push' \
        -f "config[url]=$hook" -f 'config[content_type]=json' >/dev/null
fi
echo "webhook -> $hook"
echo "push to main now triggers Jenkins. Ctrl-C to stop."
wait $pid
