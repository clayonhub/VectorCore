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
