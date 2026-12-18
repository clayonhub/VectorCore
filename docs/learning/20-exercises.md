## 20. Practical exercises and next steps

A useful improvement begins with a reproducible limitation. Pick a workload, define an observable success condition and change one mechanism at a time. Start with deletion because it touches correctness, memory and latency.

```mermaid
flowchart LR
  A[Baseline] --> B[Hypothesis] --> C[Patch] --> D[Regression tests] --> E[Measure again]
```

### How it works

The implementation retains graph vertices for deleted records. A tombstone is represented by absence from meta while the coordinates still exist. The current condition compares the dead count to integer division of stored size by four. Study that policy before moving work to a background thread.

### Trace a small example

1. Insert eight records. Delete two. Dead count equals two, so the strict comparison does not fire.
2. Delete a third record. Three exceeds two and five rows survive reconstruction.
3. Reinsert a deleted ID. Verify exact and HNSW exclude stale versions and compare behaviour after restart.

### Read the implementation

Find `void erase` in `engine/include/core.hpp` at line 152.

```cpp
  void erase(string id) {
    meta.erase(id);
    if (data.size() - meta.size() > data.size() / 4)
      rebuild();
  }
```

### Cost and alternatives

Checking the threshold is constant time after map erasure. Rebuilding processes all live points, performs graph searches and temporarily stalls other clients. Background construction would require an additional graph and a safe publication protocol.

### Failure to recognize

A naive background rebuild can publish a stale graph over newer writes. Track a generation number and reject stale builds or replay intervening operations. Check peak memory before retaining two generations.

### Interview check

**How would you demonstrate an improvement?** Keep a frozen reference dataset and correctness tests. Compare latency distributions at matched recall, memory constraints and durability settings. Publish negative results too.

### Try it

First add a deletion threshold test. Next instrument graph visit counts. Finally design a read-only offline shard migration tool that verifies per-ID checksums before cutover. Document rollback before testing it on disposable data.
