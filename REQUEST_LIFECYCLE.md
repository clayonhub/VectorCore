# Following a request

1. HTTPX or the browser posts JSON to /collections/notes/search with a bearer credential. The Go server bounds header size and read time. The handler admits up to 32 requests and derives a 20 s context.
2. The gateway hashes the key, queries PostgreSQL, checks its user limiter, accepts up to 2 MiB of JSON and replaces the external name with a scoped name such as 7_notes.
3. A text query calls FastAPI /embed with one text. Tokenizer, ONNX inference, masked mean and L2 normalization produce 384 coordinates. Go checks the stored model tag. Vector queries bypass this stage.
4. Cluster.call creates one goroutine per destination. Each serializes JSON in a protobuf Payload and invokes /vc.Engine/Search. HTTP/2 handles independent gRPC streams over TCP. Internal links assume an isolated trusted network.
5. Generated dispatch invokes Server::Search, which calls Server::call. The node parses JSON, acquires DB::run's shared lock and validates the query. The local scan or graph traversal returns up to k live records in descending score and descending ID order.
6. The server serializes results into the response envelope. gRPC status travels in trailers. Go decodes the JSON, waits for every reply, rejects failed fan-out and uses container/heap to retain global winners. The HTTP response includes results, gateway milliseconds and shard round-trip times. The SDK unwraps results.
7. Writes route by ID after a quota preflight. Each node syncs before success. A client disconnect cannot roll back a node already executing an operation.
