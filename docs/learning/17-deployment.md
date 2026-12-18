## 17. Docker, CI and Azure

A program needs its runtime libraries, configuration and a place to store data across replacement. A container image packages the executable. A named volume holds state independently of a container.

```mermaid
flowchart LR
  A[Source] --> B[Build and test] --> C[Immutable image] --> D[Runtime container] --> E[Persistent disk]
```

### How it works

The engine Dockerfile compiles generated protobuf code and GoogleTests in a build stage. The runtime stage receives the executable and shared libraries. Compose starts the gateway after PostgreSQL and storage health checks. GitHub Actions builds the stack and exercises both profiles. The Azure plan keeps each storage process on a fixed Linux host with managed disks.

### Trace a small example

1. Start a single-node stack and create a vector.
2. Replace the node container while retaining the same named volume and endpoint.
3. The DB constructor replays persistent state before the gRPC listener accepts requests.

### Read the implementation

Find `  node:` in `docker-compose.yml` at line 3.

```yaml
  node:
    image: vectorcore-node:local
    build: {context: ., dockerfile: engine/Dockerfile}
    volumes: ["primary:/data"]
    mem_limit: 1g
    cpus: 2
    healthcheck:
      test: ["CMD","node","probe"]
      interval: 5s
      timeout: 3s
      retries: 20
  pg:
```

### Cost and alternatives

One always-on host consumes 730 billable hours in a typical planning month. Two consume 1460. Stateless services can reduce idle usage through scale-to-zero. Cold starts increase initial latency. A stopped VM still incurs disk costs.

### Failure to recognize

A green TCP probe alone cannot establish storage correctness. A rolling deployment with two writers on the same directory is unsafe. A fresh Compose project name also selects new volumes.

### Interview check

**Why keep replicas fixed for the gateway?** Per-user token buckets and quota serialization are process-local. Independent replicas would admit excess work.

### Try it

Read the GitHub workflow and reproduce its build locally. Test restoring a copy of the data volume in a disposable project before attempting cloud deployment.
