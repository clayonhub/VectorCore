## 14. REST authentication and tenant boundaries

Two students can both own a collection called notes. The server must derive ownership from a verified credential before resolving a name. Think of lockers with identical numbers in separate buildings.

```mermaid
flowchart LR
  A[Bearer token] --> B[SHA256 lookup] --> C[Owner ID] --> D[Scoped collection] --> E[RPC]
```

### How it works

Generated tokens come from crypto/rand.Text. The gateway hashes the bearer credential using crypto/sha256 and PostgreSQL resolves its owner. The owner ID plus an underscore is prepended to the collection name. Listing passes only that prefix and strips it on return. Key deletion also filters by owner. Bootstrap secrets are provided by the operator.

### Trace a small example

1. Owner 4 creates notes. The internal name is 4_notes.
2. Owner 40 asking for notes resolves 40_notes. Listing prefix 4_ cannot match 40_.
3. Owner 40 requesting 4_notes actually targets 40_4_notes.

### Read the implementation

Find `key, ok := strings.CutPrefix` in `gateway/main.go` at line 101.

```go
	key, ok := strings.CutPrefix(r.Header.Get("Authorization"), "Bearer ")
	var user string
	if !ok || key == "" || db.QueryRowContext(ctx, "SELECT owner::text FROM keys WHERE digest=$1", digest(key)).Scan(&user) != nil {
		fail(w, 401)
		return
	}
	a, _ := users.LoadOrStore(user, &account{general: rate.NewLimiter(100, 150), ai: rate.NewLimiter(1, 10)})
	u := a.(*account)
	if !u.general.Allow() {
		fail(w, 429)
		return
	}
	if path == "/metrics" {
```

### Cost and alternatives

Hashing consumes O(token length) work. PostgreSQL enforces uniqueness on digest and can perform indexed lookup. One lookup per request simplifies revocation but introduces database latency. Caching would need explicit invalidation.

### Failure to recognize

These are bearer keys. Anyone who obtains one can act as the owner. Use HTTPS externally. A fast digest is appropriate for high-entropy random tokens, while human passwords require a password hashing library. The local sample keys are public.

### Interview check

**Does restricted CORS enforce authorization?** It governs access from browsers. Direct HTTP clients still need server-side ownership checks.

### Try it

Extend scripts/e2e.py with identical collection names under both keys and different metadata for the same ID. Check reads, list results, upserts and deletion independently.
