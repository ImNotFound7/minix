# 6. Logging and monitoring (Navish)

## ELK (rubric item 3)

- **Elasticsearch, Logstash, Kibana 8.19.26** run from `infra/elk/docker-compose.yml` on the host,
  keeping ~2 GB off Minikube.
- **Filebeat** DaemonSet (`deploy/logging/filebeat.yaml`) reads the `minix` namespace's container
  logs and ships them to Logstash through `host.minikube.internal:5044`.
- **Logstash** takes pod/container from the log file name, parses the app's JSON line under
  `app.*` (so `app.event` never clashes with ECS's `event` object, which first caused
  rejected documents) and writes `minix-logs-YYYY.MM.dd`.
- **Kibana dashboard "MiniX overview"** (imported by the Ansible `logging` role): engine activity
  per minute by event, traded quantity by symbol, rejected requests by reason, log lines by
  service and level, and a table of app events. Refreshes every 10 s.

## Prometheus and Grafana

kube-prometheus-stack scrapes the engine (`/metrics`) and gateway (`/actuator/prometheus`) through
ServiceMonitors. Grafana dashboard "MiniX overview": orders and trades per second, **engine p99
latency active vs preview** (what the release gate checks), book depth, gateway rate and p95,
HPA replicas and gateway CPU. The same Prometheus answers the release gate's p99 query.
