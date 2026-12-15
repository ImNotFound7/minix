# Contribution statement

| Member | GitHub | Owned |
|---|---|---|
| Digvijaysinh (A) | ImNotFound7 | **Live patching and release gate:** Argo Rollouts blue-green Rollout and preview Service, both AnalysisTemplates (trade-replay Kubernetes Job, Prometheus p99 query), replay runner and golden data. **CI/CD and containers:** Jenkins engine test stage with JUnit, replay-runner image build and tag bump, engine and replay-runner multi-stage Dockerfiles, multi-arch build script. **Monitoring:** engine Prometheus metrics (latency histogram used by the gate, book depth) and JSON logs for ELK. **Operations:** created the encrypted Vault, ran the Ansible provisioning, set up build mails, hosts and runs the demo platform. **Application and repo:** interface contract, C++ matching engine and its tests, CODEOWNERS; code owner, reviewed and merged every PR; README, architecture and release-gate sections. |
| Shivek (B) | ShivekRanjan | Gateway (Spring Boot API, persistence, Flyway schema, JSON logs, tests), web UI, Helm chart, Argo CD application, HPA, ServiceMonitors, engine HTTP API tests, demo scripts (forward with watchdog, load, bad config, failing build), market simulator, web UI profit and loss, application and Kubernetes sections. |
| Navish (C) | Nishu1508 | Tool pinning and doctor.sh, Jenkins (compose, configuration as code, Jenkinsfile, webhook tunnel), Dockerfiles for gateway and web, Ansible roles and Vault, ELK + Filebeat + Kibana dashboard, Grafana dashboard, pipeline and monitoring sections. |

Every change went through a pull request reviewed by the code owner; see the PR history on GitHub.
AI tools were used as permitted by the course.
