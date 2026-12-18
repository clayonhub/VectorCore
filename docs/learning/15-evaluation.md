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
