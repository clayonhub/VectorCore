#pragma once
#include "core.hpp"
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <shared_mutex>
#include <sys/file.h>
#include <unistd.h>
#include <zlib.h>
namespace fs = std::filesystem;
struct Missing : runtime_error {
  using runtime_error::runtime_error;
};
struct Conflict : runtime_error {
  using runtime_error::runtime_error;
};
class DB {
  map<string, Collection> cs;
  fs::path dir;
  int fd;
  size_t count = 0;
  shared_mutex mu;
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
    int d = open(dir.c_str(), O_DIRECTORY | O_RDONLY);
    if (fsync(d))
      throw runtime_error("directory sync");
    close(d);
  }
  // The exclusive writer lock keeps this byte offset consistent with every row.
  void snapshot() {
    J ops = J::array();
    for (auto &[name, c] : cs) {
      ops.push_back({"CreateCollection", c.config});
      for (auto &[id, j] : c.meta)
        ops.push_back({"Upsert",
                       {{"name", name},
                        {"id", id},
                        {"metadata", j},
                        {"vector", c.data.at(id)}}});
    }
    int f = open((dir / "temp").c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0600);
    save(f, J{{"offset", lseek(fd, 0, SEEK_END)}, {"ops", ops}}.dump());
    close(f);
    fs::rename(dir / "temp", dir / "snapshot");
    syncDir();
  }
  Collection &get(string name) {
    auto it = cs.find(name);
    if (it == cs.end())
      throw Missing("collection");
    return it->second;
  }
  void mutate(string op, J q, bool replay) {
    string name = q.at("name");
    require(!name.empty() && name.size() <= 128);
    auto log = [&]() {
      if (replay)
        return;
      string s = J::array({op, q}).dump();
      require(s.size() <= 8388608);
      uint32_t header[] = {
          0x31435756, uint32_t(s.size()),
          uint32_t(crc32(0, (const Bytef *)s.data(), s.size()))};
      // A failed append has ambiguous durability. Stop serving until recovery.
      try {
        save(fd, string((char *)header, sizeof header) + s);
      } catch (...) {
        terminate();
      }
    };
    if (op == "CreateCollection") {
      Collection c(q);
      if (cs.count(name))
        throw Conflict("exists");
      log();
      cs.emplace(name, move(c));
      return;
    }
    auto &c = get(name);
    if (op == "DeleteCollection") {
      log();
      cs.erase(name);
      return;
    }
    if (op == "DeleteVector") {
      string id = q.at("id");
      if (!c.meta.count(id))
        throw Missing("id");
      log();
      c.erase(id);
      return;
    }
    require(op == "Upsert" || op == "BatchUpsert" || op == "Insert");
    J rows = op == "BatchUpsert" ? q.at("records") : J::array({q});
    require(rows.is_array() && rows.size() && rows.size() <= 256);
    set<string> ids;
    for (auto &r : rows) {
      string id = r.at("id");
      require(id.size() && id.size() <= 128 && ids.insert(id).second);
      if (op == "Insert" && c.meta.count(id))
        throw Conflict("exists");
      c.parse(r.at("vector"));
      if (r.contains("metadata"))
        require(r["metadata"].is_object() &&
                r["metadata"].dump().size() <= 16384);
    }
    log();
    bool rebuild = false;
    for (auto &r : rows) {
      string id = r["id"];
      auto v = c.parse(r["vector"]);
      auto j = r.value("metadata", J::object());
      if (c.data.count(id)) {
        rebuild |= c.data[id] != v || !c.meta.count(id);
        c.data[id] = move(v);
        c.meta[id] = j;
      } else
        c.put(id, move(v), j);
    }
    if (rebuild)
      c.rebuild();
  }

public:
  explicit DB(fs::path path) : dir(path) {
    fs::create_directories(dir);
    auto file = dir / "wal";
    fd = open(file.c_str(), O_RDWR | O_APPEND | O_CREAT, 0600);
    if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB))
      throw runtime_error("storage unavailable");
    syncDir();
    uint64_t offset = 0, end = fs::file_size(file);
    if (fs::exists(dir / "snapshot")) {
      J snap;
      ifstream(dir / "snapshot") >> snap;
      offset = snap.at("offset");
      require(offset <= end);
      for (auto &a : snap.at("ops"))
        mutate(a[0], a[1], true);
    }
    ifstream in(file, ios::binary);
    in.seekg(offset);
    while (offset < end) {
      // Only an incomplete final frame or a bad final payload CRC is
      // disposable.
      uint32_t h[3];
      if (!in.read((char *)h, sizeof h))
        break;
      require(h[0] == 0x31435756 && h[1] <= 8388608);
      string s(h[1], 0);
      if (!in.read(s.data(), s.size()))
        break;
      if (h[2] != crc32(0, (const Bytef *)s.data(), s.size())) {
        require(offset + 12 + s.size() == end);
        break;
      }
      auto a = J::parse(s);
      mutate(a[0], a[1], true);
      offset += 12 + s.size();
    }
    if (offset < end && (ftruncate(fd, offset) || fsync(fd)))
      throw runtime_error("repair");
  }
  ~DB() { close(fd); }
  J run(string op, J q) {
    if (op == "HealthCheck")
      return J{{"ok", true}};
    if (op == "ListCollections" || op == "GetCollectionStats" ||
        op == "Search" || op == "GetVector") {
      shared_lock lock(mu);
      if (op == "ListCollections") {
        J names = J::array();
        string prefix = q.value("prefix", "");
        for (auto &[name, c] : cs)
          if (name.rfind(prefix, 0) == 0)
            names.push_back(name);
        return names;
      }
      const auto &c = get(q.at("name"));
      if (op == "Search")
        return c.search(q);
      if (op == "GetCollectionStats") {
        auto j = c.config;
        j["count"] = c.meta.size();
        j["vector_bytes"] = c.meta.size() * 4 * c.dim;
        return j;
      }
      string id = q.at("id");
      if (!c.meta.count(id))
        throw Missing("id");
      return J{
          {"id", id}, {"vector", c.data.at(id)}, {"metadata", c.meta.at(id)}};
    }
    unique_lock lock(mu);
    mutate(op, q, false);
    if (++count % 100 == 0)
      snapshot();
    return J{{"ok", true}};
  }
};
