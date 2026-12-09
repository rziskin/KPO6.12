FROM debian:trixie-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ cmake make ca-certificates && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN cmake -S . -B /build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF && cmake --build /build --target analysis_service -j2

FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends libstdc++6 ca-certificates curl && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY --from=build /build/analysis_service /app/analysis_service
RUN mkdir -p /app/data && chown -R 10001:10001 /app
USER 10001:10001
ENV HOST=0.0.0.0 PORT=8082 DATA_DIR=/app/data
EXPOSE 8082
HEALTHCHECK --interval=5s --timeout=3s --start-period=10s --retries=3 CMD curl -fsS http://127.0.0.1:${PORT}/health || exit 1
CMD ["./analysis_service"]
