# 3. Application: gateway and web UI (Shivek)

## Gateway (`app/gateway`)

Spring Boot 3.5 on Java 17. It is the only public API (`/api/v1`); the engine is internal.

| Endpoint | Behaviour |
|---|---|
| `POST /api/v1/orders` | Bean-validates the order, calls the engine, stores the order, its fills, and updates the resting orders that were hit (remaining, FILLED) |
| `DELETE /api/v1/orders/{id}` | Cancels in the engine, marks the order CANCELLED |
| `GET /api/v1/book/{symbol}` | Passes through to the engine |
| `GET /api/v1/trades?symbol=&limit=` | From PostgreSQL, oldest first, `executedAt` in UTC |

- **Schema** by Flyway (`V1__orders_and_trades.sql`); Hibernate only validates it. Engine ids are
  stored in `seq` columns that are deliberately *not unique*: the engine restarts ids every release.
- **Errors** are always `{"error": "..."}`: validation 400, engine 400/404 passed through, engine
  unreachable → 503.
- **Observability:** actuator liveness/readiness probes, `/actuator/prometheus` with a request
  latency histogram, and structured JSON logs (logstash format) with the same event fields as the
  engine (`event`, `order_id`, `symbol`, ...) so one Kibana index covers both.
- **Tests:** 8 (service unit tests with Mockito, web-layer tests with MockMvc), run in Jenkins.

## Web UI (`app/web-ui`)

One static page on nginx-unprivileged, laid out as a trading desk and refreshed every 2 s. nginx
proxies `/api/` to `minix-gateway:8080`.

- **Order ticket:** Buy/Sell, limit price (follows the last trade until edited), quantity, order value.
- **Depth ladder:** asks above, bids below, last price in the middle; depth bars per level; clicking
  a price loads it into the ticket.
- **Trade tape:** newest first with up/down ticks.
- **Your orders:** status (open, partly filled, filled, cancelled) and Cancel.
- **Profit and loss:** bought, sold, shares held, cash in minus cash out, and total profit valued at
  the last trade price. Fills are matched by the page's client order ids from both the order response
  and the trade list, so a resting order filled later by someone else is counted.
- **Header:** last, best bid/ask, spread, volume, and the build tag from `version.txt`, which Jenkins
  writes into the image, so after a push a browser refresh visibly shows the new release (rubric item 2).

There are no user accounts on purpose (the focus is delivery); "Your orders" and P&L live in the page
and reset on reload.

## Market simulator (`scripts/market-sim.py`, demo only)

A trade needs a buyer and a seller, so the simulator plays the other traders through the gateway:
a hidden fair value (random walk with news jumps), a market maker quoting five levels a side and
skewing against its inventory, informed / momentum / noise takers (immediate-or-cancel, mostly small
orders with a heavy tail), and patient limit orders that expire after 20-90 s. Ctrl-C cancels its
resting orders. It is not deployed and does not affect the pipeline.
