## 12. Distributed search and global top K

A coordinator can find the overall winners without receiving every vector. Think of taking the top three runners from each qualifying heat, assuming comparable times.

```mermaid
flowchart LR
  A[Query] --> B[Concurrent calls] --> C[Local top K] --> D[Minimum heap] --> E[Global ranking]
```

### How it works

Each shard returns k candidates ordered by the same score and ID comparison. If x misses a shard's exact top k, at least k local records outrank x. Those records also outrank it globally. Therefore an exact global winner must be in the union. This argument requires unique placement and a consistent total order. ANN may already have lost winners before merging.

### Trace a small example

1. Shard A returns 9 and 6. Shard B returns 8 and 7.
2. With k = 2 inserting 8 evicts 6. Inserting 7 evicts itself.
3. Pop into output from the end to produce [9,8].

### Read the implementation

Find `func merge` in `gateway/cluster.go` at line 27.

```go
func merge(parts []any, k int) hits {
	h := hits{}
	for _, part := range parts {
		for _, x := range part.([]any) {
			heap.Push(&h, x)
			if h.Len() > k {
				heap.Pop(&h)
			}
		}
	}
	out := make(hits, len(h))
	for i := len(out) - 1; i >= 0; i-- {
		out[i] = heap.Pop(&h).(Obj)
	}
	return out
}
```

### Cost and alternatives

At most Sk candidates reach the coordinator. Merging costs O(Sk log(k+1)) comparisons and O(k) heap space. The current RPC result buffers separately hold O(Sk) records. Concurrent response time includes the slowest shard plus merge and encoding work. A streaming merge could reduce buffering.

### Failure to recognize

If one node reports positive distance and another reports negative distance, the combined ranking is meaningless. A missing shard also invalidates the exactness proof. The API reports failure instead of silently dropping it.

### Interview check

**Why break ties with IDs?** Equal scores can straddle the kth boundary. A shared secondary ordering makes repeated exact decisions deterministic.

### Try it

Add a test with identical scores split across three shards. Compare the merge against one full sort, including cases where individual shards hold fewer than k rows.
