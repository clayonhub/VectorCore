## 10. Concurrent HTTP handling in Go

A slow shard should not freeze unrelated users. Let each handler wait independently and bound the total admitted work. A channel of fixed capacity acts like a box of entry tickets.

```mermaid
flowchart LR
  A[HTTP request] --> B[Admission slot] --> C[Account limits] --> D[Coordinator] --> E[Response]
```

### How it works

Go schedules many lightweight goroutines over OS threads. A nonblocking channel send acquires one of 32 slots. A deferred receive returns it. The handler derives a 20-second context from the request. Cluster.call passes the context to gRPC and the embedding client shares it. Incoming HTTP read and write timeouts protect separate parts of the lifecycle.

### Trace a small example

1. Admit 32 handlers waiting on slow nodes.
2. The next request hits the default branch and receives 429.
3. When a handler returns its deferred receive frees space. A later request may now enter.

### Read the implementation

Find `select {` in `gateway/main.go` at line 85.

```go
	select {
	case slots <- struct{}{}:
		defer func() { <-slots }()
	default:
		fail(w, 429)
		return
	}
	if path == "/ready" {
		_, e := cluster.call(ctx, "HealthCheck", Obj{})
		if e != nil || db.PingContext(ctx) != nil {
```

### Cost and alternatives

With 32 slots and 200 ms average admitted duration, ideal capacity is about 160 requests per second before other limits. The user limiter allows 100 per second with a burst of 150. A queue could absorb bursts but consumes memory and deadline budget.

### Failure to recognize

Waiting for an account mutex does not observe cancellation immediately. A stalled write can hold up other writes for that user. More gateway replicas would also create independent rate limits.

### Interview check

**Why use a buffered result channel in fan-out?** Each worker can finish its send even if the coordinator has yet to start receiving. Capacity matches the number of jobs.

### Try it

Use a slow test server and fire 40 concurrent requests. Count 429 responses separately from timeouts. Repeat with a smaller slot capacity.
