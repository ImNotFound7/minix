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

One static page on nginx-unprivileged: order form, live order book (top 10 per side) and recent
trades, refreshed every 2 s. nginx proxies `/api/` to `minix-gateway:8080`. The header shows the
build tag from `version.txt`, which Jenkins writes into the image, so after a push a browser
refresh visibly shows the new release (rubric item 2).
