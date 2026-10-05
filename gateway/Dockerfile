FROM golang:1.26.12-alpine AS build
RUN apk add --no-cache protobuf
WORKDIR /src
COPY proto proto
COPY scripts scripts
COPY gateway gateway
RUN sh scripts/generate.sh && cd gateway && go test ./... && CGO_ENABLED=0 go build -o /api .
FROM alpine:3.23
COPY --from=build /api /api
USER 10001
ENTRYPOINT ["/api"]
