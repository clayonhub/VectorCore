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
