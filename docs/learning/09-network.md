## 09. TCP, HTTP/2, gRPC and Protocol Buffers

A network moves bytes. Applications need a way to separate requests, identify operations, agree on encoding and return errors. Think of labelled envelopes travelling on a shared delivery route.

```mermaid
flowchart LR
  A[JSON bytes] --> B[Protobuf Payload] --> C[HTTP2 stream] --> D[C++ handler] --> E[gRPC status]
```

### How it works

TCP provides ordered reliable bytes between endpoints. HTTP/2 divides a connection into streams using frames. gRPC uses streams, message framing, metadata and status trailers. proto/vector.proto defines named unary RPCs. The protobuf Payload contains a length-delimited bytes field with JSON. Go invokes the method through ClientConn. Generated C++ dispatch deserializes the message before Server::call parses the JSON and invokes DB::run.

### Trace a small example

1. HealthCheck sends the two bytes for empty braces.
2. The protobuf field adds tag 0x0a and length 2. gRPC adds a one-byte compression flag and a four-byte message length before HTTP/2 framing.
3. The server builds a response. Go checks status before decoding response JSON. Persistent connections can serve additional streams.

### Read the implementation

Find `grpc::Status call` in `engine/src/server.cpp` at line 8.

```cpp
  grpc::Status call(string op, grpc::ServerContext *ctx, const vc::Payload *in,
                    vc::Payload *out) {
    using namespace grpc;
    if (ctx->IsCancelled())
      return Status::CANCELLED;
    try {
      auto result = db.run(op, J::parse(in->json()));
      out->set_json(result.dump());
      return Status::OK;
    } catch (Missing &) {
      return {StatusCode::NOT_FOUND, "missing"};
    } catch (Conflict &) {
      return {StatusCode::ALREADY_EXISTS, "exists"};
    } catch (J::exception &) {
      return {StatusCode::INVALID_ARGUMENT, "json"};
    } catch (invalid_argument &) {
```

### Cost and alternatives

Serialization and parsing scale with payload length. JSON float arrays often require considerably more than 4d bytes. Typed repeated float fields would reduce overhead and make malformed requests harder to express at the cost of a schema migration.

### Failure to recognize

The internal port has no TLS or authentication. Keep it private. A deadline can end a client wait while an already running operation finishes. Cancellation is checked on entry only.

### Interview check

**Why can TCP retransmission delay several streams?** A missing byte range blocks delivery of subsequent bytes on that TCP connection even when they belong to other streams.

### Try it

Trace an unknown ID from Missing through gRPC NOT_FOUND to HTTP 404 in gateway/main.go. Add a test for a cancelled context before dispatch.
