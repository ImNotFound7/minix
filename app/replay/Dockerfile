# Release-gate replay runner: run as an Argo Rollouts analysis Job against minix-engine-preview.
FROM python:3.12-slim
RUN useradd --system --uid 10001 minix
WORKDIR /replay
COPY replay.py orders.csv expected_trades.csv ./
USER 10001
ENTRYPOINT ["python3", "/replay/replay.py"]
