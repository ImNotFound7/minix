# MiniX

A mock stock exchange whose releases check themselves. A new engine version goes live only if it
produces exactly the expected trades for a fixed stream of test orders and keeps p99 order latency
under a limit. Otherwise the old version keeps serving.

CSE 816 Software Production Engineering capstone.

## Components

| Component | Tech | Path |
|---|---|---|
| engine | C++17, CMake, cpp-httplib, nlohmann/json | `app/engine/` |
| gateway | Java 17, Spring Boot 3, PostgreSQL | `app/gateway/` |
| web-ui | Static HTML/JS on nginx | `app/web-ui/` |
| replay-runner | Python 3.12 | `tools/replay-runner/` |

The engine and gateway contract (endpoints, JSON, metric names, Kubernetes names) is in
[`docs/interfaces.md`](docs/interfaces.md).

## Delivery path

```
git push → Jenkins (test, build, push, scan, bump tag in Git)
         → Argo CD syncs the Helm chart to Minikube
         → Argo Rollouts runs the release gate (trade replay + p99 latency)
         → promote, or abort and keep the old version
```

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

## Setup

- **macOS:** Docker Desktop with at least 8 GB memory; tools from Homebrew.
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
