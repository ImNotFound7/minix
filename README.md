# MiniX

A mock stock exchange whose releases check themselves. A new engine version goes live only if it
produces exactly the expected trades for a fixed stream of test orders and keeps p99 order latency
under a limit. Otherwise the old version keeps serving.

CSE 816 Software Production Engineering capstone.

**Final report:** [docs/MiniX_Final_Report.pdf](docs/MiniX_Final_Report.pdf)
(LaTeX source in `docs/report/latex`, build with `tectonic report.tex`).

## Components

| Component | Tech | Path |
|---|---|---|
| engine | C++17, CMake, cpp-httplib, nlohmann/json | `app/engine/` |
| gateway | Java 17, Spring Boot 3, PostgreSQL | `app/gateway/` |
| web-ui | Static HTML/JS on nginx | `app/web-ui/` |
| replay-runner | Python 3.12 (standard library) | `app/replay/` |

The engine and gateway contract (endpoints, JSON, metric names, Kubernetes names) is in
[`docs/interfaces.md`](docs/interfaces.md).

## Delivery path

```
git push ─webhook─▶ Jenkins: engine tests (GoogleTest) + gateway tests (JUnit)
                    → multi-arch images to Docker Hub (engine, gateway, web, replay-runner)
                    → minix-ci commits the new tags to deploy/helm/minix/values.yaml
         Argo CD ◀─ polls Git every 30 s, syncs the Helm chart to Minikube
         Argo Rollouts: new engine starts behind minix-engine-preview
                    → gate 1: trade replay Job (286 golden trades must match exactly)
                    → gate 2: Prometheus p99 order latency of the preview < 50 ms
                    → both pass: promote (blue-green switch); any fails: abort, old version keeps serving
Pod logs ─Filebeat─▶ Logstash ─▶ Elasticsearch ─▶ Kibana "MiniX overview"
Metrics ─ServiceMonitors─▶ Prometheus ─▶ Grafana "MiniX overview", HPA on the gateway
```

| Tool | Role |
|---|---|
| Git + GitHub | Source, PR review (CODEOWNERS), webhook to Jenkins |
| Jenkins (docker compose, configuration as code) | CI: tests, images, tag bump |
| Docker + Docker Compose | Images; Jenkins and ELK run from compose files |
| Ansible (roles + Ansible Vault) | Builds the whole platform; secrets only in the encrypted vault |
| Kubernetes (Minikube) + Helm | Runs the app; gateway HPA 1–3 replicas |
| Argo CD | GitOps deploy: the cluster follows Git, Jenkins never touches the cluster |
| Argo Rollouts | Blue-green engine releases with the release gate |
| ELK + Filebeat | Application logs, Kibana dashboard |
| Prometheus + Grafana | Metrics, the p99 gate query, HPA and latency dashboard |

## Ports

Use these locally so nobody collides.

| Service | Port |
|---|---|
| Jenkins | 8090 |
| gateway | 8080 |
| engine | 8081 |
| web UI | 8082 |
| Grafana | 3000 |
| Argo CD | 8443 |
| Kibana | 5601 |

## Setup

- **macOS:** Docker Desktop with at least 10 GB memory (Ansible preflight checks this); tools from Homebrew.
- **Windows:** work only inside WSL2 Ubuntu. Clone into `~/code/minix`, never under `/mnt/c/`.
  Docker Desktop with the WSL2 backend; `%UserProfile%\.wslconfig` with `memory=10GB` and
  `processors=6`, then `wsl --shutdown`.
- Everyone: `git config --global core.autocrlf input`.
- Run `scripts/doctor.sh` and compare against `docs/versions.md`.
- The cluster is only ever created by the Ansible playbook in `infra/ansible/`, never by hand.

## Working in this repo

- `main` is protected: every change goes through a pull request with one approval.
- Branches: `feat/<area>-<topic>`, e.g. `feat/engine-partial-fills`.
- Commit messages: `area: what changed`, e.g. `engine: add price-time priority for ties`.
- Merge with **Create a merge commit**, not squash.
- Never commit secrets. Credentials live in Jenkins and Ansible Vault.
- Only the `minix-ci` bot pushes to `main` directly, and only to bump image tags.

## Engine build

`scripts/engine-build.sh` compiles and tests the engine inside the pinned `gcc:14-bookworm` image,
writes GoogleTest XML to `app/engine/build/test-results/`, builds `minix-engine:dev` and checks that
it starts. Measured on the Apple Silicon demo Mac (cold cache): native arm64 about 80 s,
emulated amd64 about 90 s, so multi-arch builds stay enabled.

## Run everything

```bash
ansible-galaxy collection install -r infra/ansible/requirements.yml
cd infra/ansible && ansible-playbook site.yml --ask-vault-pass   # cluster, Argo, monitoring, secrets, Jenkins, ELK
cd ../.. && ./scripts/forward.sh                                  # localhost ports above
./scripts/tunnel.sh                                               # GitHub webhook -> local Jenkins
```

Secrets (DB password, Jenkins admin, Docker Hub and GitHub tokens, Grafana admin) live only in
`infra/ansible/group_vars/all/vault.yml`, encrypted with `ansible-vault` (template:
`infra/ansible/vault.example.yml`). Ansible writes the `minix-db` Secret and `infra/jenkins/.env` from it.

## Demo

1. **Push → live:** change something visible (e.g. the subtitle in `app/web-ui/index.html`), merge
   to `main`. Jenkins builds and pushes, Argo CD deploys, the release gate passes. Refresh
   http://localhost:8082: the header shows the new build tag.
2. **Release gate stops a bad release:** `./scripts/demo-badconfig.sh`, then
   `kubectl -n minix get rollout minix-engine -w`. The replay gets different trades, the analysis
   fails, the rollout aborts, and the web UI keeps trading on the old engine.
   `./scripts/demo-badconfig.sh revert` restores it.
3. **HPA:** `./scripts/load-gateway.sh` and `kubectl -n minix get hpa minix-gateway -w` (1 → 3).
4. **Logs:** Kibana → Dashboards → *MiniX overview* (orders, trades, rejects, per service).
5. **Metrics:** Grafana → *MiniX overview* (p99 active vs preview, HPA replicas).
6. **Build mails:** `./scripts/demo-failbuild.sh` pushes a failing engine test: the build fails and
   a FAILED mail lists the test and its error. `./scripts/demo-failbuild.sh revert` fixes it: SUCCESS mail.
7. **Live market:** `./scripts/market-sim.py` runs simulated traders on MINX (a market maker,
   informed, momentum and noise takers, patient limit orders) so the web UI shows a moving book.
   Ctrl-C cancels its resting orders.

Demos 2 and 6 push one commit straight to `main` so they finish in a few minutes. That needs a
repo admin (branch protection does not apply to admins here); anyone else can open the same change
as a PR. Each engine release starts with an empty book: resting orders live in the engine's memory
and are not carried over (see the report's known limitations).
