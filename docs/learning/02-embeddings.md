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
