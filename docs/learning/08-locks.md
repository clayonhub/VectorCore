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
