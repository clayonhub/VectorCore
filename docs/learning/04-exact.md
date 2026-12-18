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
