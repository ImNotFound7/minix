# 2. The release gate (innovation) (Digvijaysinh)

## Idea

A new engine release is promoted only if it is **provably correct and fast**:

1. Argo Rollouts starts the new version behind `minix-engine-preview`; `minix-engine` keeps
   serving the old one (blue-green).
2. Two AnalysisTemplates run against the preview:
   - **`minix-trade-replay`** (Kubernetes Job): `replay.py` sends a fixed, seeded stream of 400
     orders and cancels (`app/replay/orders.csv`) on a fresh symbol and compares the trades (buyer,
     seller, price, qty, in order) with `expected_trades.csv` (286 trades). Any difference fails.
   - **`minix-latency-p99`** (Prometheus): p99 of `minix_order_latency_seconds` for
     `service="minix-engine-preview"` must be below `engine.gate.p99Seconds` (50 ms).
3. Both pass → automatic promotion, old pods removed 30 s later. Either fails → the rollout
   aborts and traffic never moves.

The tick size is set in the Rollout's pod template, not a shared ConfigMap, so a bad value only
ever reaches the preview.

## Evidence (14 Dec, live cluster)

| Revision | Change | Replay | p99 | Result |
|---|---|---|---|---|
| 4 | Normal build `d9a8e07-26` | 286/286 match | 0.495 ms | Promoted |
| 7 | `demo-badconfig.sh`: tick 0.05 | 301 trades, differs at trade 1 (100.40 vs 100.39) | – | **Aborted**, live engine untouched |
| 8 | Revert to tick 0.01 | match | pass | Promoted |

During revision 7 the web UI kept trading on the old engine (an order at 100.27 still priced at
tick 0.01).

## A bug the gate itself had

The first live gated release was aborted although correct: replay passed, but p99 came back
`NaN`. Prometheus first scraped the new preview pod *after* the replay finished, and `rate()`
over a counter that never moved between samples is `NaN`. Because the preview is always a fresh
pod, its cumulative histogram is exactly the gate traffic, so the query now uses that (PR #23).
Note it failed *safe*: no traffic moved.

## Why this matters

Health checks prove a process runs; the replay proves the *business logic* didn't change, which is
what actually matters for an exchange. The same pattern applies to any system with a reference
output (pricing, billing, ML models).
