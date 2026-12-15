# 5. CI/CD pipeline and automation (Navish)

## Jenkins (`infra/jenkins`, `Jenkinsfile`)

Jenkins 2.541.3 LTS runs from **Docker Compose** on port 8090 with the Docker CLI and buildx, using
the host's Docker. **Configuration as code** (`casc.yaml`) creates the admin user, the `dockerhub`
and `github-token` credentials and the `minix` job at startup; secrets come from
`infra/jenkins/.env`, which Ansible writes from the Vault. No click-ops.

**Trigger:** "GitHub hook trigger for GITScm polling". Jenkins runs on a laptop, so
`scripts/tunnel.sh` opens a cloudflared quick tunnel (HTTP/2: the campus network blocks QUIC/UDP)
and points the repo webhook at it; `pollSCM H/2` is the fallback.

| Stage | What it does |
|---|---|
| Skip bot commit | Skips only if *every* new commit is minix-ci's tag bump or says `[skip ci]` |
| Engine tests | GoogleTest in the pinned gcc image, JUnit published, failure stops the build |
| Gateway tests | Maven tests inside the image build, JUnit published |
| Images | engine, gateway, web, replay-runner for **linux/amd64 + linux/arm64**, tag `<sha7>-<build>`, pushed to Docker Hub |
| Bump image tags | minix-ci commits the tags to `values.yaml`, retries if main moved |

**Build mails:** every real build ends with an email (email-ext, Gmail SMTP configured as code).
Success: commit, test counts, image tag. Failure: the failed tests with their error messages and
the last 60 log lines. Skipped bot builds send nothing. The SMTP login is in the Vault.

Two real bugs found and fixed: the tunnel never connected on the campus network (PR #8), and a
tag bump that landed on top of a teammate's merge made the next build skip that merge (PR #14).

## Ansible (`infra/ansible`)

`ansible-playbook site.yml --ask-vault-pass` builds the whole platform. Roles (also tags):
`preflight`, `cluster` (Minikube v1.36.4 + metrics-server), `platform` (Argo CD, Argo Rollouts,
kube-prometheus-stack, pinned chart versions), `secrets`, `jenkins`, `app`, `logging`.
`teardown.yml` removes it.

**Secrets:** only in `group_vars/all/vault.yml`, encrypted with **Ansible Vault**; the `secrets`
role creates the `minix-db` Secret and `infra/jenkins/.env` (mode 0600) from it.
