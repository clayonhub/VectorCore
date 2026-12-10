# VectorCore architecture

```mermaid
flowchart LR
  Browser -->|REST| Go
  SDK -->|REST| Go
  Go -->|key lookup| PostgreSQL
  Go -->|optional HTTP| MiniLM
  Go -->|gRPC| A[Shard zero]
  Go -->|gRPC| B[Optional shard one]
  A --> DiskA[WAL and snapshot]
  B --> DiskB[WAL and snapshot]
```

The public trust boundary ends at Go. Storage and inference ports stay private. The gateway runs a single process with a 32-request admission channel and per-account locks. Keys map to immutable numeric account IDs. Vector names are scoped before routing. The static order of NODES is part of the storage format operationally.

The engine catalog owns collections, each with ordered maps of float buffers, metadata and sets of adjacent IDs by level. Exact scans and HNSW share scoring. The node's single writer validates each local operation, syncs a framed WAL record, applies the change and periodically writes a snapshot. Recovery reconstructs the index before accepting connections. Dead vertices can serve as routes. Only IDs in the live metadata map are returned.

The browser extracts text locally. Embedding requests use a pinned encoder, normalized masked means and a model identifier. The playground sends both search modes the same query vector. The graph diagram is an educational sample. The dashboard obtains real shard stats. Failure simulation only changes local display.

See REQUEST_LIFECYCLE.md for a request trace and PROJECT_LIMITATIONS.md for trust assumptions.
