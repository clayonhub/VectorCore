## 13. Replication, consistency and partial failure

Splitting data across computers increases capacity. A second copy is needed to keep reading the same data when a computer fails. These are separate design decisions.

```mermaid
flowchart LR
  A[Batch] --> B[Independent commits] --> C[Collect replies] --> D[Reconcile failures]
```

### How it works

Each storage process has a local WAL. There is no inter-node commit protocol or replica. A read after a completed local update sees that node's state under its lock. A fan-out read may span different instants. An asynchronous replica would receive changes later and could return stale results or lose acknowledged updates on promotion.

### Trace a small example

1. Split records a and b across nodes.
2. A syncs a. B fails before accepting b. The HTTP call returns an error.
3. Check each ID once service is restored. Reapply the intended batch with stable IDs. For a failed collection change inspect each node privately before retrying.

### Read the implementation

Find `if failure != nil` in `gateway/cluster.go` at line 104.

```go
	if failure != nil {
		return nil, failure
	}
	switch op {
	case "Search":
		return Obj{"results": merge(parts, int(q["top_k"].(float64))), "nodes": nodes}, nil
	case "GetCollectionStats":
		var count, size float64
		for i, x := range parts {
```

### Cost and alternatives

With independent availability p for each of S required nodes, a fan-out succeeds with probability p^S. For p = 0.99 and S = 2 this is 0.9801. Shared infrastructure invalidates independence. Replication adds storage, recovery coordination and lag monitoring.

### Failure to recognize

An HTTP timeout does not undo writes. Even an idempotent upsert can overwrite a more recent edit when retried late. A partial collection creation can leave future retries failing with already-exists.

### Interview check

**What is the difference between durability and availability?** Durability concerns surviving stored data. Availability concerns being able to serve requests now. A disconnected disk can contain intact data.

### Try it

On an isolated disposable Compose project pause the second shard. Observe readiness and a search error. Resume it and confirm the original records are visible. Avoid this exercise on shared infrastructure.
