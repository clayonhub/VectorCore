# Reproducing the measurements

Use an isolated local checkout with default demo credentials. The harness creates UUID collections and drops them on success or failure. The optional restart flag restarts local storage containers and temporarily interrupts every user. Do not use it on shared infrastructure.

```sh
docker compose up --build -d --wait
python3 benchmarks/evaluate.py
python3 benchmarks/run.py 1000 --restart
python3 benchmarks/run.py 10000 --restart
docker compose down
docker compose -f docker-compose.yml -f docker-compose.distributed.yml up -d --wait --no-build
python3 benchmarks/run.py 1000 --distributed --restart
python3 benchmarks/run.py 10000 --distributed --restart
k6 run benchmarks/load.js
docker compose -f docker-compose.yml -f docker-compose.distributed.yml down
docker compose up --build
```

The last build picks up frontend/public/results.json. The distributed flag selects the Compose project for memory sampling and restarts. Run from Linux or WSL with cgroup v2 and Docker Compose. Use 100000 only on an adequately sized system after raising node memory limits, accounting for repeated JSON snapshots and watching free disk. A single slow batch can exceed the deadline. Use clean volumes and repeat in alternating order for formal comparisons. The included observations reused local volumes and include earlier test activity.

## Local measurements

Intel Core i5-10300H, WSL2, 3942624 KiB visible, Linux containers limited to two CPUs and 1 GiB each for storage. Release build, seed 42, Gaussian float inputs, 32 dimensions, cosine, batch 100, M 12, efConstruction 64, efSearch 64, k 10, 50 distinct queries reused across modes. Search times include local HTTP and API key lookup. Each run optionally restarts before measuring search. Index write time includes serialization and durability. The reported QPS field is reciprocal mean request time excluding pacing. It is not measured saturation throughput.

| Vectors | Nodes | Insert rows/s | Restart to read s | Exact median ms | HNSW median ms | ANN recall@10 |
|---:|---:|---:|---:|---:|---:|---:|
|1000|1|2474|2.17|4.08|3.56|0.984|
|10000|1|1219|10.72|6.55|4.17|0.758|
|1000|2|3419|2.13|9.38|5.52|0.994|
|10000|2|2575|4.04|6.41|10.17|0.888|

Raw per-run p50, p95, p99 and cgroup bytes are in frontend/public/results.json. With 50 samples p99 is the worst observation. Containers share a physical machine. There is no evidence of general scaling from these trials. The 1000-row run uses only 10 batches. The 10000-row run crosses the 100-mutation snapshot boundary. Restart timings combine service startup, snapshot reconstruction, WAL replay and reconnects.

The local two-node k6 run used three virtual users, one writer and two readers for 10 seconds with 60 ms sleeps. 469 of 469 checks passed. HTTP p95 was 7.18 ms. This tiny two-row workload exercises contention and request handling. Do not extrapolate it to a large index.

The separate MiniLM test used four labelled questions and one relevant document each. Exact and ANN both scored recall@2 1.0, precision@2 0.5 and MRR 1.0. It measures label relevance. The synthetic benchmark measures overlap with exact top-ten IDs. These quantities answer different questions.

For an optional external comparison export the identical vectors and queries, normalize before comparing an inner-product baseline to cosine, fix thread counts and report build, memory and recall separately. In-process compute time should be compared separately from durable HTTP requests. No third-party baseline has been run.
