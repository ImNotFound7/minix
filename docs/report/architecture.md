# 1. Architecture and design (Digvijaysinh)

## Problem and domain

MiniX is a mock stock exchange (domain: **Finance**). Exchanges have a property ordinary web apps
lack: a release that changes *which trades happen* is wrong even if every health check is green.
So MiniX's delivery pipeline doesn't stop at "the pod is running". A new matching-engine version
goes live only after it proves, on a fixed order stream, that it produces exactly the expected
trades and stays fast.

## Components

| Component | Tech | Responsibility |
|---|---|---|
| Engine | C++17, cpp-httplib, nlohmann/json | Limit order book, price-time priority matching, tick rounding, Prometheus metrics, JSON logs |
| Gateway | Java 17, Spring Boot 3.5, PostgreSQL, Flyway | Public `/api/v1`, validation, persistence of orders and trades, JSON logs, Micrometer metrics |
| Web UI | HTML/JS on nginx-unprivileged | Order form, live book and trades; header shows the running build |
| Replay runner | Python 3.12 (stdlib only) | Release-gate check: replays golden orders, compares trades |

The contract between them (endpoints, JSON, metric names, Kubernetes names, Helm keys) is
`docs/interfaces.md`, written first so all three of us could build in parallel.

## Engine design decisions

- **Prices are integers** (units of 0.0001), rounded half-up to `MINIX_TICK_SIZE`. No floating
  point in matching, so results are exact and reproducible.
- **Price-time priority** with `std::map<price, deque<Order>>` per side; trades execute at the
  resting order's price; partial fills rest.
- **Determinism:** one mutex serialises the exchange and matching never reads the clock (only the
  latency metric and log timestamps do). A seeded 5,000-operation test checks that two runs give
  identical trades, the book is never crossed and quantity is conserved.
- 30 GoogleTest cases (order book, tick rounding, determinism, and 9 HTTP tests that start a real
  server in-process).

## Delivery path

```
git push ─webhook─▶ Jenkins ─▶ tests ─▶ multi-arch images ─▶ Docker Hub
                       └─▶ minix-ci commits new tags to Git
Argo CD (polls Git) ─▶ Helm chart on Minikube ─▶ Argo Rollouts blue-green + release gate
```

Jenkins never holds cluster credentials: it only writes Git. Argo CD makes the cluster match Git
(GitOps), so every deployment is a reviewed, revertible commit.

## Tool choices (rubric "equivalent tools, justified")

| Rubric item | Used | Why |
|---|---|---|
| Deploy step | Argo CD | Pull-based GitOps: no cluster credentials in CI, drift is self-healed, rollback = `git revert` |
| Live patching | Argo Rollouts blue-green | Zero-downtime switch, and a place to run checks *before* traffic moves |
| Monitoring | Prometheus + Grafana (in addition to ELK) | ELK is for logs; the release gate needs a metrics query (p99) |
| Vault | Ansible Vault | Rubric: "tools like Vault". Encrypted in Git, used directly by the playbooks |
