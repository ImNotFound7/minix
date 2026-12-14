# 4. Kubernetes and Helm (Shivek)

One Helm chart, `deploy/helm/minix`, deployed by Argo CD from `main` (`deploy/argocd/minix-app.yaml`:
automated sync, prune, self-heal). Jenkins only changes the image tags in `values.yaml`.

| Object | Notes |
|---|---|
| `minix-engine` Rollout + `minix-engine`, `minix-engine-preview` Services | Blue-green with the release gate (section 2) |
| `minix-gateway` Deployment + Service | Startup/liveness/readiness probes; DB credentials from Secret `minix-db` (written by Ansible from the Vault) |
| `minix-gateway` **HPA** | 1–3 replicas at 60% CPU, scale-down after 60 s; needs metrics-server (Ansible enables it) and CPU requests |
| `minix-web` Deployment + Service (port 80 → 8080) | |
| `minix-postgres` StatefulSet + 1 GiB PVC | |
| ServiceMonitors (engine, gateway) | The engine one matches both engine Services so the gate can query the preview |
| Grafana dashboard ConfigMap | Loaded by the Grafana sidecar |

`values-dev.yaml` shrinks resource requests for one 8 GB Minikube node.

## HPA evidence

`scripts/load-gateway.sh` runs 20 parallel clients inside the cluster. Measured: gateway CPU
went from 7% to 204% of the 60% target and the HPA scaled 1 → 3 within about 10 s; it scales back
down a minute after the load stops.

## Demo scripts

`scripts/forward.sh` (all local ports, auto-reconnecting), `scripts/load-gateway.sh` (HPA),
`scripts/demo-badconfig.sh` (pushes a bad tick size; the release gate aborts it; `revert` restores).
