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
