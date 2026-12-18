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
