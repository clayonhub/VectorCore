FROM debian:bookworm AS build
RUN apt-get update && apt-get install -y --no-install-recommends cmake make g++ libgtest-dev nlohmann-json3-dev libgrpc++-dev protobuf-compiler-grpc libprotobuf-dev zlib1g-dev pkg-config
WORKDIR /src
COPY engine engine
COPY proto proto
RUN cmake -S engine -B /build -DCMAKE_BUILD_TYPE=Release && cmake --build /build -j2 && ctest --test-dir /build --output-on-failure
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends libgrpc++1.51 libprotobuf32 && mkdir /data && chown 10001 /data
COPY --from=build /build/node /usr/bin/node
ENV DATA_DIR=/data
USER 10001
ENTRYPOINT ["/usr/bin/node"]
