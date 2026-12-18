## 11. Deterministic placement

If a library splits its inventory across branches, readers need a stable rule for selecting a branch. A shard owns a subset of records. A partitioning function chooses that subset.

```mermaid
flowchart LR
  A[ID bytes] --> B[FNV 1a] --> C[Modulo shard count] --> D[Ordered endpoint]
```

### How it works

The standard Go hash/fnv implementation computes the 64-bit FNV-1a value over the ID bytes. Unsigned remainder by the number of nodes produces the position in NODES. A point read, update and deletion all use this same function. Collections themselves are created on every shard.

### Trace a small example

1. With two endpoints the low bit decides placement.
2. ID a maps to node zero and b to node one. Verify this in gateway/cluster_test.go.
3. Swapping endpoint order would send future reads for a to the physical machine holding b.

### Read the implementation

Find `func shard` in `gateway/cluster.go` at line 43.

```go
func shard(id string, n int) int {
	h := fnv.New64a()
	h.Write([]byte(id))
	return int(h.Sum64() % uint64(n))
}
```

### Cost and alternatives

Hashing takes O(length of ID) time and O(1) state. With uniform independent IDs expected occupancy is N/S for S shards. Consistent hashing can reduce movement on expansion but still needs actual migration.

### Failure to recognize

For a hash of 5 the remainder changes from 1 modulo 2 to 2 modulo 3. Adding an endpoint changes routing immediately while old bytes stay put. Reusing the same ID pattern across collections can also skew load.

### Interview check

**Why avoid a process-randomized hash?** Reads after restart must still reach exactly the machine that received the write.

### Try it

Generate ten thousand sequential string IDs. Count per-node frequencies for S = 2 and 3 and measure the fraction changing positions. Keep this offline.
