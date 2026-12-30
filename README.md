# VectorCore

An MIT-licensed learning project for building a vector database from scratch. The C++17 node owns the float vectors, exact ranking, HNSW graph, write-ahead log and snapshots. A Go gateway coordinates static shards, resolves PostgreSQL-backed API keys and exposes REST. The optional CPU encoder and React playground let you compare text retrieval with exact and approximate search.

**Start here** ? [Handbook](VECTORCORE_HANDBOOK.md) ? [Architecture](ARCHITECTURE.md) ? [HTTP specification](docs/openapi.json) ? [Limitations](PROJECT_LIMITATIONS.md)

## Run locally

Use Docker Compose v2 with Linux containers. Allow internet access for the initial build. No paid API key is needed.

```sh
docker compose up --build
```

Open [localhost:5173](http://localhost:5173), choose **Playground**, click **Index sample**, then **Compare**. The default question asks about recovery. Inspect the passage scores, overlap and gateway latency. Try uploading a small UTF-8 TXT or text PDF. Dashboard shows collection settings and per-shard observations. The graph and outage controls are explicitly illustrative.

The local gateway listens at [localhost:8080](http://localhost:8080/ready). Local development keys are vectorcore-local-demo-key and vectorcore-local-other-key. They are public examples. Never expose this default stack to the internet. For custom credentials see .env.example and [deployment](DEPLOYMENT_GUIDE.md). The app supports operator-provisioned accounts and API keys, with no password login.

```sh
# Stop the single-node profile while retaining its named volumes
docker compose down
# Use a separate dataset with two nodes
docker compose -f docker-compose.yml -f docker-compose.distributed.yml up --build
# Use the same file pair when stopping it
docker compose -f docker-compose.yml -f docker-compose.distributed.yml down
```

For a vector-only API run docker compose up --build api. For a storage-only service run docker compose up --build node. Internal gRPC port 50051 is accessible on the private Compose network only.

## Python example

Install Python 3.11+ and run python -m pip install ./sdk/python. The SDK has been built locally as a wheel. It has not been published.

```python
from vectorcore import VectorCore

client = VectorCore(url="http://localhost:8080", api_key="vectorcore-local-demo-key")
client.create_collection(name="notes", dimension=2, metric="cosine")
client.upsert(collection="notes", id="log", vector=[1, 0], metadata={"title":"WAL"})
client.batch_upsert("notes", [{"id":"tree", "vector":[0, 1]}])
print(client.search(collection="notes", vector=[0.9, 0.1], top_k=2))
print(client.search("notes", [0.9, 0.1], top_k=2, mode="hnsw", ef_search=32))
client.close()
```

Creation returns 409 for an existing name. Repeated upserts replace a record with that ID. Exact is the default. Cosine and dot use descending similarity. Euclidean uses negative distance. Equal scores favor lexicographically larger IDs.

## REST reference

Use Authorization with Bearer followed by your key. POST requests use JSON. All collection routes are scoped to the authenticated account. Use the API base URL shown above.

| Method and route | Operation |
|---|---|
| GET /health and /ready | Process health and storage plus PostgreSQL readiness |
| GET /metrics | Authenticated Prometheus request counter |
| GET or POST /collections | List names or create with name, dimension, metric, optional m, ef_construction and model |
| GET or DELETE /collections/{name} | Stats or delete collection |
| POST /collections/{name}/insert | Reject duplicate ID |
| POST /collections/{name}/vectors | Upsert id, vector and optional metadata object |
| POST /collections/{name}/batch | Upsert records array, up to 256 |
| GET or DELETE /collections/{name}/vectors/{id} | Read or delete one |
| POST /collections/{name}/search | Supply vector or text, top_k, mode and ef_search |
| POST /embed | Supply texts array, up to 16 strings |
| POST /keys or DELETE /keys?id=? | Generate an additional key or revoke by ID |

To create a text collection, POST /embed with texts, create a collection using its returned model and dimension, upsert vectors with matching source passages in metadata, then POST a text query. See [the executable example](benchmarks/evaluate.py). The Apache-2.0 [all-MiniLM-L6-v2 model card](https://huggingface.co/sentence-transformers/all-MiniLM-L6-v2) describes the encoder. The revision is pinned in embedding-service/download.py. Model and dependency licenses remain separate from this repository's MIT license.

## Development and verification

On Debian with g++, CMake, GoogleTest, nlohmann-json and zlib development packages, the C++ tests need no service. Build the gRPC executable with SERVER enabled and the additional packages listed in engine/Dockerfile. Run the node in a writable directory, setting DATA_DIR for durable storage.

```sh
cmake -S engine -B build -DSERVER=OFF
cmake --build build
ctest --test-dir build --output-on-failure
sh scripts/sanitize.sh address,undefined
sh scripts/sanitize.sh thread
(cd gateway && go test ./...)
# With the local default stack running
python scripts/e2e.py
python scripts/security.py
python sdk/python/test_client.py
python benchmarks/evaluate.py
# Optional browser test with Playwright and Chromium or Windows Edge
python scripts/browser.py --served
```

Go bindings are checked in. Run sh scripts/generate.sh from the root with protoc and Go installed after changing proto/vector.proto. Docker also regenerates the bindings. Run python scripts/openapi.py to regenerate the HTTP schema. CI definitions are in .github/workflows. See [benchmark commands and measured results](BENCHMARK_GUIDE.md).

## Repository map

| Path | Responsibility |
|---|---|
| engine/include, engine/src, engine/tests | C++ collection, HNSW, WAL, gRPC process, GoogleTests |
| proto, gateway | Service contract, Go routing, API, account migration |
| embedding-service | FastAPI, tokenizer and CPU ONNX Runtime |
| frontend | React, Tailwind, TypeScript, educational diagrams, measured JSON |
| sdk/python | Typed synchronous HTTPX package |
| scripts, benchmarks | Binding generation, E2E, sanitizer, evaluation and k6 workloads |
| deploy/docker, deploy/azure | Container notes, VM storage profile and preflight tools |
| docs/learning | Twenty chapters with source excerpts and exercises |

## Engineering report

A local single-node build reached healthy status for all five services. Two-node API tests confirmed placement on different nodes, global search, scoped 404s and a 503 readiness response during a shard outage. C++ tests cover metric validation, graph recall, recovery, corrupted payload, batch rejection and concurrency. Address/undefined sanitizers passed. ThreadSanitizer passed after retrying a runtime mapping failure. The SDK wheel, browser uploads, search comparison, API credentials, semantic evaluation and local mixed load were tested. Remote CI and cloud deployment remain unverified.

At 10000 32-dimensional points with efSearch 64, single-node exact and HNSW medians were 6.55 and 4.17 ms with 75.8% ANN recall@10. Two-node medians were 6.41 and 10.17 ms with 88.8% recall. These are local samples. No claim of guaranteed speedup or recall is made. [Benchmark details](BENCHMARK_GUIDE.md) include the smaller dataset and test methodology.

Start with chapters 1?5, trace a crash through 6?8, follow one distributed request through 9?14 and use 15?20 for measurement and interview practice. Also read the [request lifecycle](REQUEST_LIFECYCLE.md), [design decisions](DESIGN_DECISIONS.md), [failure matrix](FAILURE_SCENARIOS.md), [glossary](GLOSSARY.md) and [interview notes](INTERVIEW_PREPARATION.md).

The [Azure plan](DEPLOYMENT_GUIDE.md) estimates scheduled 20-hour monthly VM and disk base costs around USD 5.21 for one node or 10.43 for two before variable charges. Recheck regional eligibility and costs. No cloud resources were created.
