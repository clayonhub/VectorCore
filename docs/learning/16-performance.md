## 16. Performance engineering

When a request feels slow, find out which requests and which stage. A single average hides pauses from synchronous writes, graph construction and noisy neighbours. Start with a repeatable workload and keep the metric definitions close to the numbers.

```mermaid
flowchart LR
  A[Seeded vectors] --> B[Batch writes] --> C[Optional restart] --> D[Timed queries] --> E[Percentiles]
```

### How it works

The Python harness generates independent 32-dimensional Gaussian points. It sums elapsed batch call times including JSON, HTTP, fsync and graph work. Then it paces 50 searches per mode and records wall time for each call. The nearest-rank percentile at fraction p uses sorted element ceil(pQ), counting from one. The reciprocal of mean service time excludes pacing.

### Trace a small example

1. For 50 queries p95 is observation 48. p99 is observation 50, the maximum.
2. With one node and 10000 vectors measured median latency was about 6.55 ms exact and 4.17 ms approximate.
3. The latter retrieved 75.8 percent of exact top-ten hits. A faster result may violate your quality target.

### Read the implementation

Find `times.sort()` in `benchmarks/run.py` at line 59.

```python
        times.sort()
        report[mode]=dict(qps_without_pacing=1000/statistics.mean(times),recall_at_10=statistics.mean(recall),
                          **{"p%d_ms"%p:times[math.ceil(p*.5)-1] for p in (50,95,99)})
    print(json.dumps(report,indent=2))
    path=Path("frontend/public/results.json")
    path.parent.mkdir(exist_ok=True)
    old=json.loads(path.read_text()) if path.exists() else {}
```

### Cost and alternatives

Sorting Q observations costs O(Q log Q) and O(Q) storage. Histograms work for long-running servers. The memory sample is cgroup usage including caches. Elapsed restart time includes container and connection overhead.

### Failure to recognize

Ordering exact before HNSW may warm caches. Fifty observations are inadequate for a stable p99. Reciprocal latency at concurrency one is different from measured saturation throughput.

### Interview check

**What makes two benchmark runs comparable?** Match hardware, workload, model, precision, concurrency, warmup, durability, graph settings and quality targets. Report repetitions and spread.

### Try it

Alternate which mode runs first. Repeat five times and report median run-level p95 and recall. Use the k6 test separately to observe contention.
