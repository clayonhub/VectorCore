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
