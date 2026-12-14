# MiniX interface contract

This is the contract between the engine, the gateway, the Helm chart, Jenkins and the dashboard.
Build against it. Change it only through a PR that the owners of both sides approve.

## 1. Engine HTTP API (C++, port 8081)

All bodies are JSON (`Content-Type: application/json`). Errors always look like
`{"error": "<message>"}`.

### Field rules

| Field | Type | Rule |
|---|---|---|
| `clientOrderId` | string | 1–64 chars, chosen by the caller |
| `symbol` | string | 1–32 chars, `A-Z`, `0-9`, `-` (e.g. `MINX`, `VAL-5f7c9d8b6`) |
| `side` | string | `"BUY"` or `"SELL"` |
| `price` | number | > 0. The engine rounds it to the nearest multiple of `MINIX_TICK_SIZE` (half up) |
| `qty` | integer | 1 – 1,000,000 |
| `orderId` | integer | Assigned by the engine, increasing |
| `tradeId` | integer | Assigned by the engine, increasing |

`orderId` and `tradeId` restart from 1 when the engine restarts (every release starts with an empty
book). **The gateway must not put a UNIQUE constraint on them.**

### `POST /orders`: place a limit order

Request:
```json
{"clientOrderId": "c-1001", "symbol": "MINX", "side": "BUY", "price": 101.25, "qty": 100}
```

Response `200`:
```json
{
  "orderId": 42,
  "clientOrderId": "c-1001",
  "symbol": "MINX",
  "side": "BUY",
  "price": 101.25,
  "qty": 100,
  "remaining": 40,
  "status": "OPEN",
  "fills": [
    {
      "tradeId": 7,
      "symbol": "MINX",
      "buyOrderId": 42,
      "sellOrderId": 17,
      "buyClientOrderId": "c-1001",
      "sellClientOrderId": "c-0990",
      "price": 101.20,
      "qty": 60
    }
  ]
}
```

- `price` in the response is the rounded price.
- `status`: `OPEN` (fully or partly resting, `remaining > 0`) or `FILLED` (`remaining == 0`).
- `fills` holds the trades this order caused, in execution order. It can be empty.
- `400` for an invalid field. Rejected orders never enter the book.

### `DELETE /orders/{orderId}`: cancel the remaining quantity

Response `200`:
```json
{"orderId": 42, "status": "CANCELLED", "cancelledQty": 40}
```
`404` if the order is unknown, already filled or already cancelled.

### `GET /book/{symbol}?depth=10`: top price levels

Response `200` (an unknown symbol returns empty lists):
```json
{
  "symbol": "MINX",
  "bids": [{"price": 101.20, "qty": 300, "orders": 2}],
  "asks": [{"price": 101.30, "qty": 150, "orders": 1}]
}
```
Bids are sorted from highest price, asks from lowest. `depth` defaults to 10.

### `GET /trades?symbol=MINX&limit=100`: trades kept in memory

Response `200`, **oldest first**:
```json
{"symbol": "MINX", "trades": [ /* trade objects, same shape as in "fills" */ ]}
```
`limit` is optional (default: all trades). With `limit`, the engine returns the most recent
`limit` trades, still oldest first.

### Health and metrics

| Path | Response |
|---|---|
| `GET /health/live` | `200 {"status":"UP"}` while the process runs |
| `GET /health/ready` | `200 {"status":"UP"}` once the HTTP server accepts requests |
| `GET /metrics` | Prometheus text format, see section 3 |

### Configuration (environment variables)

| Variable | Default | Meaning |
|---|---|---|
| `MINIX_TICK_SIZE` | `0.01` | Price tick. Comes from Helm value `engine.tickSize`, set in the pod template |
| `MINIX_PORT` | `8081` | HTTP port |

### Matching rules

1. A buy matches the lowest-priced sell at or below its limit. A sell matches the highest-priced buy at or above its limit.
2. At the same price, the lower `orderId` (earlier order) fills first.
3. The trade executes at the resting order's price.
4. Partial fills are allowed. The remainder rests in the book.
5. A cancel removes the remaining quantity.
6. Orders for one symbol are processed one at a time, in arrival order. The engine never reads the wall clock while matching, so the same input always gives the same trades.

## 2. Gateway HTTP API (Java, port 8080)

The gateway exposes the same operations under `/api/v1`, with the **same request and response
JSON** as the engine. The public order id is the engine's `orderId`.

| Method | Path | Behaviour |
|---|---|---|
| `POST` | `/api/v1/orders` | Validate, call engine `POST /orders`, store the order and its fills in PostgreSQL, return the engine response |
| `DELETE` | `/api/v1/orders/{orderId}` | Call engine `DELETE /orders/{orderId}`, mark the order `CANCELLED` in PostgreSQL |
| `GET` | `/api/v1/book/{symbol}` | Pass through to the engine |
| `GET` | `/api/v1/trades?symbol=MINX&limit=100` | From PostgreSQL, oldest first. Each trade also has `executedAt` (UTC, ISO-8601) |
| `GET` | `/actuator/health/liveness`, `/actuator/health/readiness` | Probes |
| `GET` | `/actuator/prometheus` | Micrometer metrics |

If the engine is unreachable, the gateway returns `503 {"error": "engine unavailable"}`.

Database column mapping: `orders.seq` = engine `orderId`, `trades.seq` = engine `tradeId`.
Order `status` in the database is `OPEN`, `FILLED` or `CANCELLED`. All timestamps are UTC.

Gateway configuration (environment variables):

| Variable | Example |
|---|---|
| `MINIX_ENGINE_URL` | `http://minix-engine:8081` |
| `SPRING_DATASOURCE_URL` | `jdbc:postgresql://minix-postgres:5432/minix` |
| `SPRING_DATASOURCE_USERNAME` | from Secret `minix-db`, key `username` |
| `SPRING_DATASOURCE_PASSWORD` | from Secret `minix-db`, key `password` |

## 3. Metrics

### Engine (`GET /metrics`)

| Metric | Type | Labels | Meaning |
|---|---|---|---|
| `minix_orders_total` | counter | `side` = `buy` / `sell`, `result` = `accepted` / `rejected` | Orders received by `POST /orders` |
| `minix_trades_total` | counter | – | Trades executed |
| `minix_order_latency_seconds` | histogram | – | Time to handle one `POST /orders`, from parsed request to response |
| `minix_book_depth` | gauge | `side` = `bid` / `ask` | Resting orders across all symbols |

Histogram buckets (seconds): `0.0005, 0.001, 0.0025, 0.005, 0.01, 0.025, 0.05, 0.1, 0.25, +Inf`,
with `_bucket{le="..."}`, `_sum` and `_count`.

Example:
```
# TYPE minix_orders_total counter
minix_orders_total{side="buy",result="accepted"} 120
# TYPE minix_order_latency_seconds histogram
minix_order_latency_seconds_bucket{le="0.0005"} 95
minix_order_latency_seconds_bucket{le="+Inf"} 120
minix_order_latency_seconds_sum 0.041
minix_order_latency_seconds_count 120
```

### Gateway

Micrometer's `http_server_requests_seconds` (histogram enabled), served at `/actuator/prometheus`.

### The `service` label

Prometheus adds a `service` label from the ServiceMonitor. The engine ServiceMonitor must select
**both** `minix-engine` and `minix-engine-preview`, so the release gate can query only the preview:
```
histogram_quantile(0.99, sum(rate(minix_order_latency_seconds_bucket{service="minix-engine-preview"}[1m])) by (le))
```

## 4. Kubernetes names (namespace `minix`)

| Thing | Name |
|---|---|
| Engine Services | `minix-engine` (active), `minix-engine-preview` |
| Gateway Service | `minix-gateway` (port 8080) |
| Web UI Service | `minix-web` (port 80, forwarded to 8082 locally) |
| PostgreSQL Service | `minix-postgres` (port 5432), database `minix` |
| DB Secret | `minix-db`, keys `username`, `password` (created by Ansible) |
| Engine tick size | `MINIX_TICK_SIZE` env in the Rollout pod template, from `engine.tickSize` (per release, not a shared ConfigMap) |
| Engine release | Argo Rollout `minix-engine` (blue-green), AnalysisTemplates `minix-trade-replay`, `minix-latency-p99` |
| Container port name | `http` on every app container (ServiceMonitors use it) |
| Pod label | `app.kubernetes.io/name: <component>` (`minix-engine`, `minix-gateway`, `minix-web`) |

## 5. Images and Helm values

Images: `docker.io/imnotfound/minix-engine`, `minix-gateway`, `minix-web`,
`minix-replay-runner`. Tag: `<short-git-sha>-<build-number>`.

Jenkins rewrites exactly these keys in `deploy/helm/minix/values.yaml`:
```yaml
engine:
  image:
    repository: docker.io/imnotfound/minix-engine
    tag: "<tag>"
  tickSize: "0.01"
gateway:
  image:
    repository: docker.io/imnotfound/minix-gateway
    tag: "<tag>"
web:
  image:
    repository: docker.io/imnotfound/minix-web
    tag: "<tag>"
replay:
  image:
    repository: docker.io/imnotfound/minix-replay-runner
    tag: "<tag>"
```
