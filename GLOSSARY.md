# Glossary

| Term | Meaning here |
|---|---|
| ANN | Approximate nearest neighbours. Some true winners can be missed. |
| Collection | Named records with one metric and dimension. |
| Dimension | Number of float coordinates per record. |
| Embedding | Learned numerical description of text. |
| HNSW | Hierarchical Navigable Small World graph. |
| M | Maximum links per vertex per layer in this implementation. |
| efConstruction | Candidate budget while linking a new vertex. |
| efSearch | Candidate budget at query time, raised to at least k. |
| Tombstone | Logically deleted ID retained temporarily for traversal. |
| WAL | Write-ahead log of mutation frames. |
| CRC32 | Accidental payload corruption check. No authentication. |
| fsync | Request to flush a file through the OS storage stack. |
| Snapshot | Live records plus the byte offset where replay resumes. |
| RPC | Remote procedure call with request, response and status. |
| Shard | One partition selected by deterministic hashing. |
| Replica | Another copy of a partition. Deferred here. |
| Fan-out | Concurrent requests to multiple owners. |
| Recall@k | Fraction of relevant IDs found among up to k hits. |
| MRR | Mean reciprocal rank of the first relevant hit. |
| p95 | A duration at or below which 95 percent of observations fall. |
| Idempotence | Repeating an operation produces the same logical end state. |
