# Failure scenarios

| Event | Observed or expected behavior | Operator action |
|---|---|---|
| Process exits after acknowledged write | Synced WAL reconstructs local state | Restart with same directory and verify IDs |
| Partial header or short payload | Recovery truncates incomplete tail | Preserve a copy before diagnosis |
| CRC mismatch at EOF | Last frame discarded even if previously acknowledged | Reconcile against a backup or source dataset |
| Bad magic, oversized length, interior CRC failure | Startup fails | Restore a consistent copy. Never remove arbitrary bytes |
| Damaged length pointing beyond EOF | Can resemble an interrupted append | Header lacks a checksum. Inspect a copy before restarting |
| Interrupted snapshot | Leftover temp ignored. Previous snapshot plus WAL used | Verify offset is within retained WAL |
| Unreadable snapshot | Startup fails | On a stopped copy with intact full WAL, set snapshot aside and replay from zero |
| WAL sync fails | Node terminates. Commit outcome uncertain | Restore disk availability and check row before retry |
| Snapshot fails after WAL sync | Mutation may already be committed | Check free space and reconcile |
| Shard unavailable | Readiness and full search unavailable | Restore original endpoint and volume. Never silently shrink NODES |
| Partial collection creation or drop | Union list may show a name whose stats fail | Stop writes. Inspect local catalogs on private network. Reconcile missing or extra collection manually using matching config |
| Partial batch | Different shards may commit independently | Retry identical stable IDs after checking for newer updates |
| PostgreSQL down | Readiness fails and key lookup may look like 401 | Restore original accounts with original numeric IDs |
| Model unavailable | Embedding path fails. BYOV remains usable | Restore pinned version before adding text |
| Out of memory | Kernel may kill container mid-operation | Increase headroom or reduce dataset before recovery |

## Storage format

A WAL frame uses native uint32 magic 0x31435756, uint32 JSON byte length up to 8388608 and uint32 zlib CRC32 of payload, followed by a UTF-8 JSON pair [operation, request]. Use little-endian Linux. Version is encoded in the magic. The snapshot JSON stores offset and ops, an ordered reconstruction list. A snapshot is written every 100 successful live mutations per process, including collection changes. It never truncates the WAL. Back up the whole stopped directory together and preserve account mappings. No encryption, snapshot checksum or automatic off-host backup is supplied.
