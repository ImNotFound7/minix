# Pinned versions

Everyone uses these. `scripts/doctor.sh` prints what you have; Ansible's `preflight` role enforces them.
Change a pin only through a PR.

## On your machine (Mac, or WSL2 Ubuntu on Windows)

| Tool | Version | Mac | WSL2 Ubuntu |
|---|---|---|---|
| Docker | Engine 29.x, at least 8 GB memory | Docker Desktop | Docker Desktop, WSL2 backend, WSL integration on |
| minikube | 1.39.0 | `brew install minikube` | official Linux binary |
| Kubernetes (cluster) | v1.36.4 | set by Ansible | set by Ansible |
| kubectl | 1.36.x or 1.37.x | `brew install kubectl` | official Linux binary |
| Helm | **3.x** (3.22.2), not Helm 4 | `brew install helm@3` then `brew link --force helm@3` | official Linux binary v3.22.2 |
| Java | 17 (Temurin or OpenJDK), and `JAVA_HOME` must point to it | `brew install openjdk@17` or SDKMAN | `sdk install java 17.0.17-tem` |
| Maven | 3.9.11 via `./mvnw` (nothing to install) | – | – |
| ansible-core | 2.18 or newer | `pipx install ansible-core` | same |
| kubernetes.core | 6.5.0 | `ansible-galaxy collection install kubernetes.core:==6.5.0` | same |
| Python | 3.12 or newer | Homebrew | `apt install python3` |
| Git | 2.40 or newer | Homebrew | `apt install git` (not Git for Windows) |
| cloudflared | 2026.x, demo host only (GitHub webhook tunnel) | `brew install cloudflared` | not needed |

## Inside containers (pinned in Dockerfiles and Helm values)

| Image | Used by |
|---|---|
| `gcc:14-bookworm` | engine build and tests |
| `debian:bookworm-slim` | engine runtime |
| `eclipse-temurin:17-jre` | gateway runtime |
| `nginx` (pinned tag in its Dockerfile) | web UI |
| `python:3.12-slim` | replay runner |
| `postgres:16` | database |
| `jenkins/jenkins:2.541.3-lts-jdk17` | Jenkins (docker compose) |
| `elasticsearch`, `logstash`, `kibana` `:8.19.26` | ELK (docker compose) |
| `elastic/filebeat:8.19.26` | log shipper DaemonSet in Minikube |

Helm chart versions for Argo CD, Argo Rollouts and kube-prometheus-stack are pinned in
`infra/ansible/group_vars/all/vars.yml`.
