# Design decisions

| Choice | Benefit | Cost |
|---|---|---|
| C++17 maps and ID edges | Ownership and iterator lifetime are visible | Tree lookups, allocations, poor locality |
| Negative Euclidean score | One comparator for all metrics | Convert sign for ordinary distance |
| Fixed random seed 42 | Reproducible insertion sequence | Reordering input still changes the graph |
| Reciprocal pruning with nearest M | Simple edge invariant | May isolate points, especially with ties |
| Shared catalog mutex | Easy deletion and snapshot safety | Updates block unrelated collections |
| Append and fsync per local operation | Explicit recovery point | Sync latency per batch |
| Named RPCs with JSON bytes | Same DB entry point for tests and gRPC | Weaker schema and extra parsing |
| Per-account API keys | No password or session machinery | Account provisioning is operator-managed |
| One coordinator | Local quotas and static routing | Single failure point |
| Fixed graph sample | Inspectable learning aid | Cannot debug a live traversal |
| Fixed Linux storage hosts | Local ext4 and explicit disk assignment | Idle VM and disk costs |

The optional replication, external ANN baseline and MCP server are deferred. See docs/PROGRESS.md for the implementation sequence.
