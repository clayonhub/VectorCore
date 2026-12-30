1. Exact search keeps the best k score and ID pairs. Larger IDs win ties. Negative Euclidean distance makes every ranking descending. Cosine rejects zero norms.
2. HNSW passes seeded recall test. Reciprocal pruning can isolate vertices.
3. Linux WAL and snapshots pass restart and partial write tests. No log compaction.
4. A shared mutex protects all collections. Concurrent test passed. Snapshots block readers.
5. C++ gRPC builds. Bindings generated from named RPCs with a JSON envelope.
6-8. Go tests and two-node HTTP smoke test passed using locally compiled binaries in containers. FNV-1a routes a and b to different nodes. Tenant checks returned 404. Quotas assume one gateway.
9. Pinned MiniLM model, masked pooling and labelled retrieval tested on four queries. Text over 256 tokens is truncated.
10. Vite production build and Edge test passed for sample, TXT upload, compare and mobile dashboard. Graph and outage toggle are educational.
11. SDK live CRUD, batch, error handling and wheel build passed. Python 3.11+ required.
12. Both topologies were benchmarked on WSL with 1k and 10k vectors. k6 passed. A failed mapping at TSan startup required a retry. Azure remains a documented plan.
13. Twenty source-linked chapters consolidated. Single-node Compose healthy, served PDF and TXT browser test passed after configuring JavaScript MIME for the worker.
