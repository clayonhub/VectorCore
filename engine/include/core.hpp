#pragma once
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <queue>
#include <random>
#include <set>
using J = nlohmann::json;
using namespace std;
using V = vector<float>;
using Hit = pair<double, string>;
using Heap = priority_queue<Hit, vector<Hit>, greater<Hit>>;
inline void require(bool valid) {
  if (!valid)
    throw invalid_argument("invalid input");
}
struct Collection {
  J config;
  map<string, V> data;
  map<string, J> meta;
  int dim, m, construction;
  string metric;
  Collection(J c)
      : config(c), dim(c.at("dimension")), m(c.value("m", 12)),
        construction(c.value("ef_construction", 64)),
        metric(c.value("metric", "cosine")) {
    for (auto key : {"dimension", "m", "ef_construction"})
      if (c.contains(key))
        require(c.at(key).is_number_integer() && c.at(key) >= 1 &&
                c.at(key) <= 4096);
    require(dim >= 1 && dim <= 4096 && m >= 2 && m <= 64 && construction >= m &&
            construction <= 1024 &&
            (metric == "cosine" || metric == "dot" || metric == "euclidean"));
    config.update(
        J{{"metric", metric}, {"m", m}, {"ef_construction", construction}});
  }
  V parse(const J &a) const {
    require(a.is_array() && a.size() == dim);
    V v = a.get<V>();
    bool nz = false;
    for (float f : v) {
      require(isfinite(f));
      nz |= f != 0;
    }
    require(nz || metric != "cosine");
    return v;
  }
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
  mt19937 rng{42};
  map<string, vector<set<string>>> graph;
  string entry;
  int height = -1;
  vector<Hit> explore(const V &q, string start, int layer, int ef) const {
    // Expand the strongest frontier item. The weakest retained hit is the
    // cutoff.
    priority_queue<Hit> todo;
    Heap best;
    set<string> seen{start};
    todo.emplace(score(q, data.at(start)), start);
    best.push(todo.top());
    while (!todo.empty()) {
      auto cur = todo.top();
      todo.pop();
      if (best.size() == ef && cur < best.top())
        break;
      for (auto &id : graph.at(cur.second)[layer]) {
        if (!seen.insert(id).second)
          continue;
        Hit next{score(q, data.at(id)), id};
        if (best.size() < ef || next > best.top()) {
          todo.push(next);
          best.push(next);
          if (best.size() > ef)
            best.pop();
        }
      }
    }
    vector<Hit> out;
    while (!best.empty()) {
      out.push_back(best.top());
      best.pop();
    }
    reverse(out.begin(), out.end());
    return out;
  }
  void linkNode(string id) {
    int level = 0;
    while (level < 24 && rng() % m == 0)
      level++;
    graph[id].resize(level + 1);
    auto &v = data.at(id);
    string p = entry;
    for (int l = height; l >= 0; l--) {
      auto hits = explore(v, p, l, l > level ? 1 : construction);
      p = hits.front().second;
      if (l > level)
        continue;
      hits.resize(min(hits.size(), size_t(m)));
      for (auto &[s, x] : hits) {
        graph[id][l].insert(x);
        auto &edges = graph[x][l];
        edges.insert(id);
        // Remove both directions together to preserve reciprocal adjacency.
        if (edges.size() > m) {
          Hit worst{INFINITY, ""};
          for (auto &y : edges)
            worst = min(worst, Hit{score(data.at(x), data.at(y)), y});
          edges.erase(worst.second);
          graph[worst.second][l].erase(x);
        }
      }
    }
    if (level > height) {
      height = level;
      entry = id;
    }
  }
  void rebuild() {
    graph.clear();
    height = -1;
    rng.seed(42);
    for (auto it = data.begin(); it != data.end();) {
      if (!meta.count(it->first))
        it = data.erase(it);
      else
        ++it;
    }
    for (auto &[id, v] : data)
      linkNode(id);
  }
  void put(string id, V v, J metadata) {
    bool exists = data.count(id);
    data[id] = move(v);
    meta[id] = metadata;
    if (exists)
      rebuild();
    else
      linkNode(id);
  }
  void erase(string id) {
    meta.erase(id);
    if (data.size() - meta.size() > data.size() / 4)
      rebuild();
  }

  J search(J q) const {
    for (auto key : {"top_k", "ef_search"})
      if (q.contains(key))
        require(q.at(key).is_number_integer() && q.at(key) >= 1 &&
                q.at(key) <= 4096);
    auto v = parse(q.at("vector"));
    int k = q.value("top_k", 5);
    require(k > 0 && k <= 100);
    Heap h;
    string mode = q.value("mode", "exact");
    require(mode == "exact" || mode == "hnsw");
    int ef = q.value("ef_search", 64);
    require(ef >= 1 && ef <= 4096);
    if (mode == "hnsw" && height >= 0) {
      string p = entry;
      for (int l = height; l > 0; l--)
        p = explore(v, p, l, 1)[0].second;
      for (auto &[s, id] :
           explore(v, p, 0, max(ef, k) + int(data.size() - meta.size()))) {
        if (meta.count(id))
          h.emplace(s, id);
        if (h.size() == k)
          break;
      }
    } else
      for (auto &[id, x] : data) {
        if (!meta.count(id))
          continue;
        h.emplace(score(v, x), id);
        if (h.size() > k)
          h.pop();
      }
    J out = J::array();
    while (!h.empty()) {
      auto [s, id] = h.top();
      h.pop();
      out.push_back({{"id", id}, {"score", s}, {"metadata", meta.at(id)}});
    }
    reverse(out.begin(), out.end());
    return out;
  }
};
