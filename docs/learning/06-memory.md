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
