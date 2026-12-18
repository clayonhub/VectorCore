## 07. Write-ahead logging and recovery

Imagine recording each bank transaction in a journal before updating a running total. After an interruption you can reconstruct the total. A snapshot saves you from replaying the entire history.

```mermaid
flowchart LR
  A[Validate] --> B[Append frame] --> C[Sync] --> D[Apply] --> E[Acknowledge]
```

### How it works

DB::mutate validates a complete local operation. Each frame holds three native uint32 values followed by UTF-8 JSON. On little-endian Linux the magic 0x31435756 spells VWC1 in byte order. Length is payload bytes. zlib CRC32 covers the payload. A successful fsync requests persistence from the OS. Every hundred live mutations in a process the writer serializes live rows and the next byte offset to temp, syncs it, renames it to snapshot and syncs the directory. Startup reads the snapshot and resumes the retained WAL at that offset.

### Trace a small example

1. A 44-byte payload occupies 56 bytes including its header.
2. If a snapshot represents the first frame, replay begins at offset 56.
3. A following complete frame is applied once. An incomplete trailing frame is truncated. An invalid magic or interior payload checksum fails recovery.

### Read the implementation

Find `static void save` in `engine/include/db.hpp` at line 24.

```cpp
  static void save(int f, string bytes) {
    size_t i = 0;
    while (i < bytes.size()) {
      auto n = write(f, bytes.data() + i, bytes.size() - i);
      if (n <= 0)
        throw runtime_error("write");
      i += n;
    }
    if (fsync(f))
      throw runtime_error("sync");
  }
  void syncDir() {
```

### Cost and alternatives

Normal append costs O(payload bytes) plus sync latency and indexing. Snapshot storage and temporary memory grow with live data. Recovery rebuilds graph links even with a snapshot. A segmented WAL could bound replay files but requires careful retention rules.

### Failure to recognize

Syncing a temporary file alone does not persist a directory rename. Header corruption, hardware write-cache behavior and unvalidated network filesystem semantics can still lose data. A torn write and corruption of the final acknowledged payload cannot always be distinguished.

### Interview check

**Can a failed request have committed?** Yes. A crash after sync but before the response leaves a replayable operation. Retrying the same upsert restores the same logical row.

### Try it

Run the recovery and checksum tests in engine/tests/test.cpp. Make a disposable two-frame WAL and change one payload byte in the first frame. Verify startup refuses to skip that interior corruption.
