# Gateway image. The jar is platform-independent, so Maven runs natively on the build
# machine ($BUILDPLATFORM) even for multi-arch builds; only the JRE stage is per-platform.
FROM --platform=$BUILDPLATFORM eclipse-temurin:17-jdk AS build
WORKDIR /src
COPY mvnw pom.xml ./
COPY .mvn .mvn
RUN ./mvnw -B -q dependency:go-offline
COPY src src
RUN ./mvnw -B -q package -DskipTests

# Runs the tests but never fails the build, so the JUnit XML is always exported (like the engine).
FROM build AS test
RUN mkdir /out \
 && (./mvnw -B -q test; echo $? > /out/exit-code) \
 && cp target/surefire-reports/*.xml /out/ 2>/dev/null || true

FROM scratch AS test-results
COPY --from=test /out /

FROM eclipse-temurin:17-jre AS runtime
RUN useradd --system --uid 10001 minix
COPY --from=build /src/target/minix-gateway.jar /app/minix-gateway.jar
USER 10001
EXPOSE 8080
ENV TZ=UTC
ENTRYPOINT ["java", "-XX:MaxRAMPercentage=75", "-jar", "/app/minix-gateway.jar"]
