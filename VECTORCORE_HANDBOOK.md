# VectorCore handbook

Read in numerical order. Run each example locally on disposable collections. Line numbers refer to this edition.

## 01. What problem does VectorCore solve?

Imagine a library where a reader asks how to recover after a crash and the relevant page says replay the journal. A literal substring check misses it. A learned representation lets you rank related passages, while a database gives those passages identities and makes them retrievable after restart.

```mermaid
flowchart LR
  A[Question] --> B[Encoder] --> C[Rank vectors] --> D[Read metadata]
```

### How it works

A collection is a named set of records sharing a dimension d and scoring rule. A record ties one string ID to d numbers and JSON. Retrieval by ID answers a precise question. Retrieval by score orders plausible answers. The encoder is optional because a client can supply these numbers itself.

### Trace a small example

1. Create a cosine collection with d = 2.
2. Store log at [1,0] and heap at [0,1].
3. Ask with [0.9,0.1]. The first coordinate dominates, so log wins. These toy coordinates illustrate geometry only.

### Read the implementation

Find `struct Collection` in `engine/include/core.hpp` at line 17.

```cpp
struct Collection {
  J config;
  map<string, V> data;
  map<string, J> meta;
  int dim, m, construction;
  string metric;
  Collection(J c)
      : config(c), dim(c.at("dimension")), m(c.value("m", 12)),
        construction(c.value("ef_construction", 64)),
        metric(c.value("metric", "cosine")) {
```

### Cost and alternatives

The raw numerical payload is N ? d ? 4 bytes. Two points need 16 bytes before identifiers and graph data. An inverted index is often cheaper for exact product codes. Try combining lexical and vector results if identifiers matter.

### Failure to recognize

Returning only a score removes the evidence a reader needs to judge relevance. Keep the source and passage in metadata. Treat metadata as untrusted user content.

### Interview check

**Why separate encoding from storage?** Existing clients can reuse their own models and exact search remains testable without downloading model weights.

### Try it

Use the SDK to store the two toy points. Retrieve one by ID and then search the same collection. Explain why the responses have different fields.


## 02. From words to coordinates

A sentence has variable length. A database needs a fixed number of coordinates per item. Picture averaging positions on a map. The individual positions influence the center, and empty seats should contribute nothing.

```mermaid
flowchart LR
  A[Text] --> B[Token IDs] --> C[Hidden states] --> D[Masked mean] --> E[Unit vector]
```

### How it works

The tokenizer adds special tokens, pads the batch and truncates at 256 tokens. MiniLM returns a 384-dimensional state per token. For binary attention mask m, take u = sum(m_i h_i) / sum(m_i). Return u divided by max(norm(u), 1e-12). The model revision travels with the vectors.

### Trace a small example

1. Suppose states are [2,0], [0,2] and padding [8,8].
2. Apply mask [1,1,0] and divide by two to get [1,1].
3. Normalize to [0.7071,0.7071]. Padding would otherwise bias the average.

### Read the implementation

Find `def embed` in `embedding-service/service.py` at line 26.

```python
def embed(batch: Batch):
    rows = tok.encode_batch(batch.texts)
    mask = np.array([x.attention_mask for x in rows], dtype=np.int64)
    inputs = {"input_ids":np.array([x.ids for x in rows],dtype=np.int64),
              "attention_mask":mask,"token_type_ids":np.zeros_like(mask)}
    states = session.run(None,inputs)[0]
    pooled = (states * mask[:,:,None]).sum(axis=1) / mask.sum(axis=1,keepdims=True)
    vectors = pooled / np.maximum(np.linalg.norm(pooled,axis=1,keepdims=True),1e-12)
    return {**health(),"vectors":vectors.tolist()}
```

### Cost and alternatives

Pooling B sentences of length T costs O(BTd) operations and the hidden states occupy O(BTd) space. Dense attention includes pairwise token interactions proportional to T squared per head. Length bucketing can reduce padding but adds scheduling complexity.

### Failure to recognize

Two unrelated encoders can both emit 384 coordinates. A dimension check cannot detect that mismatch. The text search route compares the stored model tag and the service tag. Raw vector callers remain responsible for provenance.

### Interview check

**Does coordinate 17 mean a fixed word?** The representation is distributed across coordinates. A coordinate has meaning in relation to the trained model and its other dimensions.

### Try it

Encode the same short phrase alone and beside a long passage. Check that the cosine between the two versions stays close to one. Deliberately remove masking in a local test and measure the change.


## 03. Similarity and mathematical intuition

Choose what counts as close before choosing an index. A compass measures direction. A ruler measures displacement. A dot product also rewards large magnitudes. The distinction changes which record wins.

```mermaid
flowchart LR
  A[Query and record] --> B[Coordinate products] --> C[Aggregate] --> D[Descending score]
```

### How it works

Expanding the squared distance gives sum((x_i-y_i)^2) = x?x + y?y - 2x?y. The dot product equals norm(x) norm(y) cos(theta), so dividing by both norms removes scale. For unit vectors, squared distance is 2 - 2cos(theta). VectorCore negates Euclidean distance to keep larger scores better. Dot product fits magnitude-sensitive ranking, cosine fits direction-sensitive text and Euclidean fits geometric positions in common units.

### Trace a small example

1. Use q = [1,0], a = [10,0], b = [1,1].
2. Dot scores are 10 and 1. Cosines are 1 and about 0.707.
3. Negative distances are -9 and -1. Euclidean therefore picks b.

### Read the implementation

Find `double score` in `engine/include/core.hpp` at line 48.

```cpp
  double score(const V &a, const V &b) const {
    double ab = 0, aa = 0, bb = 0, d = 0;
    for (int i = 0; i < dim; i++) {
      double x = a[i], y = b[i];
      ab += x * y;
      aa += x * x;
      bb += y * y;
      d += (x - y) * (x - y);
    }
    return metric == "dot"      ? ab
           : metric == "cosine" ? ab / sqrt(aa * bb)
                                : -sqrt(d);
  }
```

### Cost and alternatives

Each pair costs O(d) time and constant accumulator space. Double intermediates limit rounding during accumulation of float inputs. Pre-normalizing once could save repeated norm calculations but would change the stored values if originals were dropped.

### Failure to recognize

The zero vector has length d but zero norm. Cosine division is undefined. Reject it for cosine. Reject empty vectors for every metric, and reject NaN and infinity before they corrupt heap ordering.

### Interview check

**Why avoid using negative squared distance everywhere?** Its order agrees with negative distance, but clients expecting distance in original units would receive a different score.

### Try it

Add a GoogleTest with the pair above. Then normalize a and b and verify the identity with a floating point tolerance.


## 04. Exact nearest neighbours

Keeping every score just to return five wastes memory. Think of five qualifying seats. Once they are filled, compare each applicant with the weakest seated person.

```mermaid
flowchart LR
  A[Live rows] --> B[Compute score] --> C[Push heap] --> D[Remove minimum] --> E[Reverse]
```

### How it works

Maintain a min-heap ordered by score and then string ID. By induction, after i rows it holds the greatest min(i,k) pairs. Adding one candidate can displace only the minimum of that set plus the newcomer. Discarded rows were already behind k retained rows. Pop repeatedly and reverse to show strongest first.

### Trace a small example

1. For k = 2 read scores 4, 1, 7, 3.
2. The first overflow discards 1 and the second discards 3.
3. Pops yield 4 then 7. Reverse them. Equal scores favor the larger ID in both languages.

### Read the implementation

Find `for (auto &[id, x] : data)` in `engine/include/core.hpp` at line 183.

```cpp
      for (auto &[id, x] : data) {
        if (!meta.count(id))
          continue;
        h.emplace(score(v, x), id);
        if (h.size() > k)
          h.pop();
      }
    J out = J::array();
```

### Cost and alternatives

A dense scan needs O(Nd + N log(k+1)) time and O(k) retained hits. Here checking membership in the live metadata tree adds O(N log N) worst case, plus string comparisons and copied output metadata. Full sorting uses O(N) score storage and O(N log N) comparisons.

### Failure to recognize

A max-heap would evict the best item. Forgetting to skip tombstones can also turn deleted content into visible results.

### Interview check

**Why keep a slow search mode?** It gives a correctness reference for ANN and can be competitive when the collection is small or graph traversal is expensive.

### Try it

Write an independent sort-based test oracle. Generate random scores with ties, use k larger than the collection and compare ordered IDs.


## 05. Building and searching HNSW

A road map uses highways for long jumps and streets near the destination. HNSW samples a sparse hierarchy of vertices above a dense base. One point may appear at many heights.

```mermaid
flowchart LR
  A[Highest entry] --> B[Greedy descent] --> C[Explore frontier] --> D[Select neighbours] --> E[Prune both ends]
```

### How it works

Each successful random promotion has probability approximately 1/M, so expected membership at level l is N/M^l. Here heights stop at 24. Insertion navigates above the new height with ef = 1. At shared layers explore keeps a max-heap frontier and a bounded min-heap of promising candidates. Stop when the strongest pending item is weaker than the worst retained hit and the beam is full. Link the closest M and prune reciprocal edges. The tallest insertion becomes the entry.

### Trace a small example

1. With N = 144 and M = 12 expect roughly 12 points on layer one and one on layer two.
2. Start at that top point. Descend from the best vertex found at each upper layer.
3. For k = 3 and efSearch = 16 explore the base with at least 16 candidates. Tombstones may guide navigation but cannot be returned.

### Read the implementation

Find `void linkNode` in `engine/include/core.hpp` at line 98.

```cpp
  void linkNode(string id) {
    int level = 0;
    while (level < 24 && rng() % m == 0)
      level++;
    graph[id].resize(level + 1);
    auto &v = data.at(id);
    string p = entry;
    for (int l = height; l >= 0; l--) {
      auto hits = explore(v, p, l, l > level ? 1 : construction);
      p = hits.front().second;
      if (l > level)
        continue;
      hits.resize(min(hits.size(), size_t(m)));
      for (auto &[s, x] : hits) {
        graph[id][l].insert(x);
        auto &edges = graph[x][l];
        edges.insert(id);
        // Remove both directions together to preserve reciprocal adjacency.
        if (edges.size() > m) {
          Hit worst{INFINITY, ""};
          for (auto &y : edges)
            worst = min(worst, Hit{score(data.at(x), data.at(y)), y});
          edges.erase(worst.second);
```

### Cost and alternatives

Expected layer memberships sum to about NM/(M-1). Each has at most M links. For V scored vertices the arithmetic costs O(Vd) with additional heap and tree lookup costs. V can reach N. Practical HNSW variants use diversity heuristics and a larger base degree. This version uses nearest-only selection, ordered sets and one degree cap.

### Failure to recognize

Reciprocal pruning can detach points. Larger ef cannot rescue an unreachable component. After more than a quarter of stored points become dead the graph is rebuilt. Changed vectors also trigger rebuilding. A restart can change insertion order and approximate answers.

### Interview check

**Do sparse layers guarantee logarithmic search?** No. Expected layer size says nothing about reliable progress through a particular neighbour graph.

### Try it

Instrument explore to count distance evaluations. Sweep ef from 8 to 256 and plot recall against visited vertices. Include a dataset of identical vectors to reveal the tie policy.


## 06. C++ ownership and memory

A graph edge must still identify its destination after a container grows. Imagine writing a library card number instead of the current shelf position. IDs remain usable when the storage layout changes.

```mermaid
flowchart LR
  A[DB owns collections] --> B[Collection owns maps] --> C[IDs reference vectors] --> D[Rebuild links]
```

### How it works

DB stores collections by value. Each vector owns contiguous float storage through std::vector. Separate maps hold values and live metadata. A graph entry owns a vector of sets of neighbouring strings. Destructors release nested allocations when a collection goes out of scope. Moving a vector into a map transfers its buffer under the default allocator.

### Trace a small example

1. Insert a 384-coordinate row. Its buffer alone uses 1536 bytes.
2. Erase its metadata. A traversal may still need its coordinates.
3. Rebuild clears edges, erases dead rows using the iterator returned by erase and links surviving IDs again.

### Read the implementation

Find `void rebuild` in `engine/include/core.hpp` at line 130.

```cpp
  void rebuild() {
    graph.clear();
    height = -1;
    rng.seed(42);
    for (auto it = data.begin(); it != data.end();) {
      if (!meta.count(it->first))
        it = data.erase(it);
      else
        ++it;
    }
    for (auto &[id, v] : data)
      linkNode(id);
```

### Cost and alternatives

N = 10000 at d = 384 means 15360000 payload bytes, about 14.65 MiB. Tree nodes, strings, allocator bookkeeping and temporary JSON add overhead. Integer row slots in flat arrays improve locality but require stable remapping during compaction.

### Failure to recognize

A reference to an erased map value dangles. Reusing iterators after erase or allowing a reference to escape the database lock can turn a harmless read into undefined behavior.

### Interview check

**Why is vector_bytes lower than container memory?** It counts live float payloads only. It excludes tombstones, graph links, process libraries and cached pages.

### Try it

Compare vector_bytes with the cgroup measurement in benchmarks/run.py. Increase M while keeping d constant. Predict which measurement grows.


## 07. Write-ahead logging and recovery

Imagine recording each bank transaction in a journal before updating a running total. After an interruption you can reconstruct the total. A snapshot saves you from replaying the entire history.

```mermaid
flowchart LR
  A[Validate] --> B[Append frame] --> C[Sync] --> D[Apply] --> E[Acknowledge]
```

### How it works

DB::mutate validates a complete local operation. Each frame holds three native uint32 values followed by UTF-8 JSON. On little-endian Linux the magic 0x31435756 spells VWC1 in byte order. Length is payload bytes. zlib CRC32 covers the payload. A successful fsync requests persistence from the OS. Every hundred live mutations in a process the writer serializes live rows and the next byte offset to temp, syncs it, renames it to snapshot and syncs the directory. Startup reads the snapshot and resumes the retained WAL at that offset.

### Trace a small example

1. A 44-byte payload occupies 56 bytes including its header.
2. If a snapshot represents the first frame, replay begins at offset 56.
3. A following complete frame is applied once. An incomplete trailing frame is truncated. An invalid magic or interior payload checksum fails recovery.

### Read the implementation

Find `static void save` in `engine/include/db.hpp` at line 24.

```cpp
  static void save(int f, string bytes) {
    size_t i = 0;
    while (i < bytes.size()) {
      auto n = write(f, bytes.data() + i, bytes.size() - i);
      if (n <= 0)
        throw runtime_error("write");
      i += n;
    }
    if (fsync(f))
      throw runtime_error("sync");
  }
  void syncDir() {
```

### Cost and alternatives

Normal append costs O(payload bytes) plus sync latency and indexing. Snapshot storage and temporary memory grow with live data. Recovery rebuilds graph links even with a snapshot. A segmented WAL could bound replay files but requires careful retention rules.

### Failure to recognize

Syncing a temporary file alone does not persist a directory rename. Header corruption, hardware write-cache behavior and unvalidated network filesystem semantics can still lose data. A torn write and corruption of the final acknowledged payload cannot always be distinguished.

### Interview check

**Can a failed request have committed?** Yes. A crash after sync but before the response leaves a replayable operation. Retrying the same upsert restores the same logical row.

### Try it

Run the recovery and checksum tests in engine/tests/test.cpp. Make a disposable two-frame WAL and change one payload byte in the first frame. Verify startup refuses to skip that interior corruption.


## 08. Readers, writers and synchronization

Two searches can inspect a shelf together. Moving the shelf while someone reads it needs coordination. In C++ unsynchronized conflicting accesses with a writer can be a data race and cause undefined behavior.

```mermaid
flowchart LR
  A[Request] --> B[Acquire lock] --> C[Read or mutate] --> D[Copy response] --> E[Release]
```

### How it works

DB::run uses shared ownership of one mutex for queries and exclusive ownership for mutations. Lock objects release automatically on return or exception. A writer owns validation, WAL append, updates and snapshot as one critical section. HealthCheck bypasses this lock. The gateway also serializes writes per account for quota accounting.

### Trace a small example

1. Reader A acquires a shared lock. Reader B joins it.
2. Writer C waits for both readers to release ownership.
3. C appends and applies its update. A later reader observes the new row. Ordering of waiting threads is implementation dependent.

### Read the implementation

Find `shared_lock lock` in `engine/include/db.hpp` at line 182.

```cpp
      shared_lock lock(mu);
      if (op == "ListCollections") {
        J names = J::array();
        string prefix = q.value("prefix", "");
        for (auto &[name, c] : cs)
          if (name.rfind(prefix, 0) == 0)
            names.push_back(name);
        return names;
      }
      const auto &c = get(q.at("name"));
      if (op == "Search")
        return c.search(q);
      if (op == "GetCollectionStats") {
        auto j = c.config;
        j["count"] = c.meta.size();
        j["vector_bytes"] = c.meta.size() * 4 * c.dim;
```

### Cost and alternatives

One 20 ms critical section limits serialized work to at most 50 operations per second at that duration. More threads cannot change the bound. Per-collection locks could improve unrelated operations but need a consistent lock order with catalog and WAL locks.

### Failure to recognize

If one path takes catalog then collection while another takes collection then catalog, each can wait forever. This circular dependency is a deadlock. Long scans can also delay writers without a cycle.

### Interview check

**Does passing ThreadSanitizer prove safety?** It checks observed executions. An untested interleaving or an atomic operation with a logical race can escape detection.

### Try it

Extend the concurrency test with two collections. Time reads on one while an update forces graph reconstruction on the other. Explain the observed tail latency.


## 09. TCP, HTTP/2, gRPC and Protocol Buffers

A network moves bytes. Applications need a way to separate requests, identify operations, agree on encoding and return errors. Think of labelled envelopes travelling on a shared delivery route.

```mermaid
flowchart LR
  A[JSON bytes] --> B[Protobuf Payload] --> C[HTTP2 stream] --> D[C++ handler] --> E[gRPC status]
```

### How it works

TCP provides ordered reliable bytes between endpoints. HTTP/2 divides a connection into streams using frames. gRPC uses streams, message framing, metadata and status trailers. proto/vector.proto defines named unary RPCs. The protobuf Payload contains a length-delimited bytes field with JSON. Go invokes the method through ClientConn. Generated C++ dispatch deserializes the message before Server::call parses the JSON and invokes DB::run.

### Trace a small example

1. HealthCheck sends the two bytes for empty braces.
2. The protobuf field adds tag 0x0a and length 2. gRPC adds a one-byte compression flag and a four-byte message length before HTTP/2 framing.
3. The server builds a response. Go checks status before decoding response JSON. Persistent connections can serve additional streams.

### Read the implementation

Find `grpc::Status call` in `engine/src/server.cpp` at line 8.

```cpp
  grpc::Status call(string op, grpc::ServerContext *ctx, const vc::Payload *in,
                    vc::Payload *out) {
    using namespace grpc;
    if (ctx->IsCancelled())
      return Status::CANCELLED;
    try {
      auto result = db.run(op, J::parse(in->json()));
      out->set_json(result.dump());
      return Status::OK;
    } catch (Missing &) {
      return {StatusCode::NOT_FOUND, "missing"};
    } catch (Conflict &) {
      return {StatusCode::ALREADY_EXISTS, "exists"};
    } catch (J::exception &) {
      return {StatusCode::INVALID_ARGUMENT, "json"};
    } catch (invalid_argument &) {
```

### Cost and alternatives

Serialization and parsing scale with payload length. JSON float arrays often require considerably more than 4d bytes. Typed repeated float fields would reduce overhead and make malformed requests harder to express at the cost of a schema migration.

### Failure to recognize

The internal port has no TLS or authentication. Keep it private. A deadline can end a client wait while an already running operation finishes. Cancellation is checked on entry only.

### Interview check

**Why can TCP retransmission delay several streams?** A missing byte range blocks delivery of subsequent bytes on that TCP connection even when they belong to other streams.

### Try it

Trace an unknown ID from Missing through gRPC NOT_FOUND to HTTP 404 in gateway/main.go. Add a test for a cancelled context before dispatch.


## 10. Concurrent HTTP handling in Go

A slow shard should not freeze unrelated users. Let each handler wait independently and bound the total admitted work. A channel of fixed capacity acts like a box of entry tickets.

```mermaid
flowchart LR
  A[HTTP request] --> B[Admission slot] --> C[Account limits] --> D[Coordinator] --> E[Response]
```

### How it works

Go schedules many lightweight goroutines over OS threads. A nonblocking channel send acquires one of 32 slots. A deferred receive returns it. The handler derives a 20-second context from the request. Cluster.call passes the context to gRPC and the embedding client shares it. Incoming HTTP read and write timeouts protect separate parts of the lifecycle.

### Trace a small example

1. Admit 32 handlers waiting on slow nodes.
2. The next request hits the default branch and receives 429.
3. When a handler returns its deferred receive frees space. A later request may now enter.

### Read the implementation

Find `select {` in `gateway/main.go` at line 85.

```go
	select {
	case slots <- struct{}{}:
		defer func() { <-slots }()
	default:
		fail(w, 429)
		return
	}
	if path == "/ready" {
		_, e := cluster.call(ctx, "HealthCheck", Obj{})
		if e != nil || db.PingContext(ctx) != nil {
```

### Cost and alternatives

With 32 slots and 200 ms average admitted duration, ideal capacity is about 160 requests per second before other limits. The user limiter allows 100 per second with a burst of 150. A queue could absorb bursts but consumes memory and deadline budget.

### Failure to recognize

Waiting for an account mutex does not observe cancellation immediately. A stalled write can hold up other writes for that user. More gateway replicas would also create independent rate limits.

### Interview check

**Why use a buffered result channel in fan-out?** Each worker can finish its send even if the coordinator has yet to start receiving. Capacity matches the number of jobs.

### Try it

Use a slow test server and fire 40 concurrent requests. Count 429 responses separately from timeouts. Repeat with a smaller slot capacity.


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


## 12. Distributed search and global top K

A coordinator can find the overall winners without receiving every vector. Think of taking the top three runners from each qualifying heat, assuming comparable times.

```mermaid
flowchart LR
  A[Query] --> B[Concurrent calls] --> C[Local top K] --> D[Minimum heap] --> E[Global ranking]
```

### How it works

Each shard returns k candidates ordered by the same score and ID comparison. If x misses a shard's exact top k, at least k local records outrank x. Those records also outrank it globally. Therefore an exact global winner must be in the union. This argument requires unique placement and a consistent total order. ANN may already have lost winners before merging.

### Trace a small example

1. Shard A returns 9 and 6. Shard B returns 8 and 7.
2. With k = 2 inserting 8 evicts 6. Inserting 7 evicts itself.
3. Pop into output from the end to produce [9,8].

### Read the implementation

Find `func merge` in `gateway/cluster.go` at line 27.

```go
func merge(parts []any, k int) hits {
	h := hits{}
	for _, part := range parts {
		for _, x := range part.([]any) {
			heap.Push(&h, x)
			if h.Len() > k {
				heap.Pop(&h)
			}
		}
	}
	out := make(hits, len(h))
	for i := len(out) - 1; i >= 0; i-- {
		out[i] = heap.Pop(&h).(Obj)
	}
	return out
}
```

### Cost and alternatives

At most Sk candidates reach the coordinator. Merging costs O(Sk log(k+1)) comparisons and O(k) heap space. The current RPC result buffers separately hold O(Sk) records. Concurrent response time includes the slowest shard plus merge and encoding work. A streaming merge could reduce buffering.

### Failure to recognize

If one node reports positive distance and another reports negative distance, the combined ranking is meaningless. A missing shard also invalidates the exactness proof. The API reports failure instead of silently dropping it.

### Interview check

**Why break ties with IDs?** Equal scores can straddle the kth boundary. A shared secondary ordering makes repeated exact decisions deterministic.

### Try it

Add a test with identical scores split across three shards. Compare the merge against one full sort, including cases where individual shards hold fewer than k rows.


## 13. Replication, consistency and partial failure

Splitting data across computers increases capacity. A second copy is needed to keep reading the same data when a computer fails. These are separate design decisions.

```mermaid
flowchart LR
  A[Batch] --> B[Independent commits] --> C[Collect replies] --> D[Reconcile failures]
```

### How it works

Each storage process has a local WAL. There is no inter-node commit protocol or replica. A read after a completed local update sees that node's state under its lock. A fan-out read may span different instants. An asynchronous replica would receive changes later and could return stale results or lose acknowledged updates on promotion.

### Trace a small example

1. Split records a and b across nodes.
2. A syncs a. B fails before accepting b. The HTTP call returns an error.
3. Check each ID once service is restored. Reapply the intended batch with stable IDs. For a failed collection change inspect each node privately before retrying.

### Read the implementation

Find `if failure != nil` in `gateway/cluster.go` at line 104.

```go
	if failure != nil {
		return nil, failure
	}
	switch op {
	case "Search":
		return Obj{"results": merge(parts, int(q["top_k"].(float64))), "nodes": nodes}, nil
	case "GetCollectionStats":
		var count, size float64
		for i, x := range parts {
```

### Cost and alternatives

With independent availability p for each of S required nodes, a fan-out succeeds with probability p^S. For p = 0.99 and S = 2 this is 0.9801. Shared infrastructure invalidates independence. Replication adds storage, recovery coordination and lag monitoring.

### Failure to recognize

An HTTP timeout does not undo writes. Even an idempotent upsert can overwrite a more recent edit when retried late. A partial collection creation can leave future retries failing with already-exists.

### Interview check

**What is the difference between durability and availability?** Durability concerns surviving stored data. Availability concerns being able to serve requests now. A disconnected disk can contain intact data.

### Try it

On an isolated disposable Compose project pause the second shard. Observe readiness and a search error. Resume it and confirm the original records are visible. Avoid this exercise on shared infrastructure.


## 14. REST authentication and tenant boundaries

Two students can both own a collection called notes. The server must derive ownership from a verified credential before resolving a name. Think of lockers with identical numbers in separate buildings.

```mermaid
flowchart LR
  A[Bearer token] --> B[SHA256 lookup] --> C[Owner ID] --> D[Scoped collection] --> E[RPC]
```

### How it works

Generated tokens come from crypto/rand.Text. The gateway hashes the bearer credential using crypto/sha256 and PostgreSQL resolves its owner. The owner ID plus an underscore is prepended to the collection name. Listing passes only that prefix and strips it on return. Key deletion also filters by owner. Bootstrap secrets are provided by the operator.

### Trace a small example

1. Owner 4 creates notes. The internal name is 4_notes.
2. Owner 40 asking for notes resolves 40_notes. Listing prefix 4_ cannot match 40_.
3. Owner 40 requesting 4_notes actually targets 40_4_notes.

### Read the implementation

Find `key, ok := strings.CutPrefix` in `gateway/main.go` at line 101.

```go
	key, ok := strings.CutPrefix(r.Header.Get("Authorization"), "Bearer ")
	var user string
	if !ok || key == "" || db.QueryRowContext(ctx, "SELECT owner::text FROM keys WHERE digest=$1", digest(key)).Scan(&user) != nil {
		fail(w, 401)
		return
	}
	a, _ := users.LoadOrStore(user, &account{general: rate.NewLimiter(100, 150), ai: rate.NewLimiter(1, 10)})
	u := a.(*account)
	if !u.general.Allow() {
		fail(w, 429)
		return
	}
	if path == "/metrics" {
```

### Cost and alternatives

Hashing consumes O(token length) work. PostgreSQL enforces uniqueness on digest and can perform indexed lookup. One lookup per request simplifies revocation but introduces database latency. Caching would need explicit invalidation.

### Failure to recognize

These are bearer keys. Anyone who obtains one can act as the owner. Use HTTPS externally. A fast digest is appropriate for high-entropy random tokens, while human passwords require a password hashing library. The local sample keys are public.

### Interview check

**Does restricted CORS enforce authorization?** It governs access from browsers. Direct HTTP clients still need server-side ownership checks.

### Try it

Extend scripts/e2e.py with identical collection names under both keys and different metadata for the same ID. Check reads, list results, upserts and deletion independently.


## 15. Relevance evaluation and guardrails

A graph can perfectly imitate exact search while the encoder misunderstands a question. Evaluate these two sources of error separately. First choose a ground truth and define what counts as a hit.

```mermaid
flowchart LR
  A[Labelled query] --> B[Embed] --> C[Retrieve] --> D[Compare labels] --> E[Aggregate]
```

### How it works

For retrieved set A and relevant set R, recall is intersection size divided by the size of R. Precision here divides by the actual number returned. Reciprocal rank is one divided by the first relevant position, or zero on a miss. MRR averages it over queries. For ANN recall replace R with the exact top-k IDs. The four semantic queries each have a single manually labelled answer.

### Trace a small example

1. For relevant IDs a and c, retrieve b, c, d.
2. Intersection contains c. Precision is 1/3, recall is 1/2 and reciprocal rank is 1/2.
3. If a second query misses entirely then MRR over the pair is 1/4.

### Read the implementation

Find `def metrics` in `benchmarks/evaluate.py` at line 5.

```python
def metrics(ids, relevant):
    hits = [i+1 for i,x in enumerate(ids) if x in relevant]
    return dict(recall=len(hits)/len(relevant), precision=len(hits)/len(ids) if ids else 0,
                reciprocal_rank=1/hits[0] if hits else 0)

```

### Cost and alternatives

With a hash set of labels, checking k results takes expected O(k) time. The browser limits input to 512 KiB, 12 PDF pages and 9600 characters, then splits into at most 16 chunks. Token-aware overlapping windows cost additional storage but reduce broken sentences.

### Failure to recognize

Characters and tokens are different units. A 600-character chunk may exceed the model window. Text extraction is local and limited, yet a malicious compressed PDF could exhaust browser memory. Use trusted samples.

### Interview check

**Why can precision be only 0.5 on a perfect top-two demo?** There is one labelled relevant item. Returning it and another item produces one hit in two slots.

### Try it

Add a paraphrase, an ambiguous question with two acceptable documents and a hard negative sharing vocabulary. Recalculate both metrics and explain changes.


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


## 17. Docker, CI and Azure

A program needs its runtime libraries, configuration and a place to store data across replacement. A container image packages the executable. A named volume holds state independently of a container.

```mermaid
flowchart LR
  A[Source] --> B[Build and test] --> C[Immutable image] --> D[Runtime container] --> E[Persistent disk]
```

### How it works

The engine Dockerfile compiles generated protobuf code and GoogleTests in a build stage. The runtime stage receives the executable and shared libraries. Compose starts the gateway after PostgreSQL and storage health checks. GitHub Actions builds the stack and exercises both profiles. The Azure plan keeps each storage process on a fixed Linux host with managed disks.

### Trace a small example

1. Start a single-node stack and create a vector.
2. Replace the node container while retaining the same named volume and endpoint.
3. The DB constructor replays persistent state before the gRPC listener accepts requests.

### Read the implementation

Find `  node:` in `docker-compose.yml` at line 3.

```yaml
  node:
    image: vectorcore-node:local
    build: {context: ., dockerfile: engine/Dockerfile}
    volumes: ["primary:/data"]
    mem_limit: 1g
    cpus: 2
    healthcheck:
      test: ["CMD","node","probe"]
      interval: 5s
      timeout: 3s
      retries: 20
  pg:
```

### Cost and alternatives

One always-on host consumes 730 billable hours in a typical planning month. Two consume 1460. Stateless services can reduce idle usage through scale-to-zero. Cold starts increase initial latency. A stopped VM still incurs disk costs.

### Failure to recognize

A green TCP probe alone cannot establish storage correctness. A rolling deployment with two writers on the same directory is unsafe. A fresh Compose project name also selects new volumes.

### Interview check

**Why keep replicas fixed for the gateway?** Per-user token buckets and quota serialization are process-local. Independent replicas would admit excess work.

### Try it

Read the GitHub workflow and reproduce its build locally. Test restoring a copy of the data volume in a disposable project before attempting cloud deployment.


## 18. Whole-system walkthrough

You can debug a distributed application by following one record from creation to response. Keep a list of boundaries and what each component knows. The SDK knows the user-visible name. Only the coordinator needs the node list.

```mermaid
flowchart LR
  A[HTTPX] --> B[Gateway] --> C[Storage RPCs] --> D[Local ranking] --> E[Merge] --> F[SDK hits]
```

### How it works

VectorCore.search builds a JSON request. gateway/main.go handler authenticates the key and sets the internal name. Cluster.call schedules one Search RPC per node with a shared context. Server::call invokes DB::run. Collection::search computes local winners under a shared lock. The coordinator ranks the union and the Python client returns the results field.

### Trace a small example

1. Use dimension 2, cosine, a = [1,0] and b = [0,1]. Send q = [3,4].
2. The norm is 5. Scores are 3/5 and 4/5. Shard one returns b and shard zero returns a.
3. Global sorting returns b then a. Metadata identifies the source. Text search adds encoding and a model compatibility check before fan-out.

### Read the implementation

Find `def search` in `sdk/python/vectorcore.py` at line 66.

```python
    def search(self, collection: str, vector: list[float], top_k: int=5, mode: Literal["exact","hnsw"]="exact", ef_search: int=64) -> list[Hit]:
        return self._call("POST", path(collection)+"/search",json=dict(vector=vector,top_k=top_k,mode=mode,ef_search=ef_search))["results"]
```

### Cost and alternatives

The approximate latency budget is authentication plus optional inference and stats plus maximum shard round trip plus merge and serialization. A 3 ms gateway overhead, 8 ms inference and parallel 4 and 7 ms calls give approximately 18 ms ignoring other stages.

### Failure to recognize

Client timeouts, gateway deadlines and server work are separate. An SDK timeout shorter than the gateway deadline can hide a successful server write. Keep stable IDs for reconciliation.

### Interview check

**Where would you look if results differ after restart?** Compare exact IDs first, then placement, stored vectors, metric, encoder revision and graph rebuild order. Approximate answers may change even when exact data survives.

### Try it

Trace a real query using the HTTP response nodes array. Compare maximum reported RPC time with gateway ms and the wall-clock duration measured in Python.


## 19. Defending your design in an interview

A strong technical answer states a property, identifies the enforcing code, shows a test and names the boundary. Practice this sequence so that you can reason about an unfamiliar failure instead of recalling a slogan.

```mermaid
flowchart LR
  A[Requirement] --> B[Invariant] --> C[Mechanism] --> D[Evidence] --> E[Limit]
```

### How it works

Start with the exact reference. Its heap invariant supports the merge proof. Then show that HNSW introduces candidate selection error. Separate local crash recovery from cross-shard consistency. Use a concrete test as evidence for each claim and distinguish a measured value from a mathematical bound.

### Trace a small example

1. An interviewer asks whether recall is at least 90 percent.
2. The unit test counts correct IDs over 20 queries times ten relevant positions. Its threshold is 180 of 200 on one seeded fixture.
3. The larger 32-dimensional run reached 75.8 percent on one shard. Explain why the fixture cannot guarantee arbitrary workloads.

### Read the implementation

Find `TEST(Graph` in `engine/tests/test.cpp` at line 21.

```cpp
TEST(Graph, recall) {
  Collection c(J{{"dimension", 8}});
  mt19937 gen(7);
  auto sample = [&]() {
    V v(8);
    for (auto &x : v)
      x = normal_distribution<float>()(gen);
    return v;
  };
  for (int i = 0; i < 500; i++)
    c.put(to_string(i), sample(), {});
  c.erase("1");
  EXPECT_GT(c.height, 0);
  int found = 0;
  for (int i = 0; i < 20; i++) {
    J q = {{"vector", sample()}, {"top_k", 10}};
    auto ref = c.search(q);
    q["mode"] = "hnsw";
```

### Cost and alternatives

Increasing ef generally trades additional distance evaluations and temporary state for a better candidate pool. Increasing M affects persistent graph memory and build work too. Exact scans avoid candidate loss at O(Nd) arithmetic.

### Failure to recognize

Do not call the system highly available because two machines are running. Each owns different rows. Losing either blocks full search. Explain the observable 503 and the recovery procedure.

### Interview check

**What would you change first for frequent updates?** Measure rebuild time and lock contention. Consider versioned immutable graph entries plus tombstones and periodic rebuilding, with explicit duplicate suppression and memory limits.

### Try it

Record a two-minute explanation of why the distributed heap is correct. Then defend the WAL acknowledgement point against a crash before reply. Compare your answers with chapters 7 and 12.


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
