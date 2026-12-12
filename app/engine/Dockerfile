# Build context: app/engine
# Stages: toolchain -> build -> test / test-results (used by scripts/engine-build.sh) -> runtime (default)

FROM gcc:14-bookworm AS toolchain
RUN apt-get update \
 && apt-get install -y --no-install-recommends cmake \
 && rm -rf /var/lib/apt/lists/*

FROM toolchain AS build
WORKDIR /src
COPY CMakeLists.txt .
COPY src ./src
COPY tests ./tests
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
 && cmake --build build -j"$(nproc)"

# Runs the tests but never fails the build, so the XML report is always exported.
FROM build AS test
RUN mkdir /out \
 && (./build/minix-tests --gtest_output=xml:/out/engine-tests.xml; echo $? > /out/exit-code)

FROM scratch AS test-results
COPY --from=test /out /

FROM debian:bookworm-slim AS runtime
RUN useradd --system --uid 10001 minix
COPY --from=build /src/build/minix-engine /usr/local/bin/minix-engine
USER 10001
EXPOSE 8081
ENTRYPOINT ["/usr/local/bin/minix-engine"]
