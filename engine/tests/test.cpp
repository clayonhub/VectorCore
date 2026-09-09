#include "core.hpp"
#include <gtest/gtest.h>
TEST(Core, metrics) {
  for (string metric : {"cosine", "dot", "euclidean"}) {
    Collection c(J{{"dimension", 2}, {"metric", metric}});
    c.put("a", {2, 0}, {});
    c.put("b", {-1, 0}, {});
    EXPECT_EQ(c.search({{"vector", {1, 0}}, {"top_k", 1}})[0]["score"],
              metric == "dot"      ? 2
              : metric == "cosine" ? 1
                                   : -1);
    EXPECT_THROW(c.parse({1}), invalid_argument);
    EXPECT_THROW(c.parse({1, NAN}), invalid_argument);
    EXPECT_THROW(c.parse({1, INFINITY}), invalid_argument);
    if (metric == "cosine")
      EXPECT_THROW(c.parse({0, 0}), invalid_argument);
    c.erase("a");
    EXPECT_EQ(c.search({{"vector", {1, 0}}})[0]["id"], "b");
  }
}
TEST(Graph, recall) {
  Collection c(J{{"dimension", 8}});
  mt19937 gen(7);
  auto sample = [&]() {
    V v(8);
    for (auto &x : v)
      x = normal_distribution<float>()(gen);
    return v;
  };
  for (int i = 0; i < 500; i++)
    c.put(to_string(i), sample(), {});
  c.erase("1");
  EXPECT_GT(c.height, 0);
  int found = 0;
  for (int i = 0; i < 20; i++) {
    J q = {{"vector", sample()}, {"top_k", 10}};
    auto ref = c.search(q);
    q["mode"] = "hnsw";
    for (auto &h : c.search(q)) {
      EXPECT_NE(h["id"], "1");
      for (auto &r : ref)
        found += h == r;
    }
  }
  EXPECT_GE(found, 180);
}
#include "db.hpp"
#include <sys/wait.h>
#include <thread>
J row = {{"name", "x"}, {"id", "a"}, {"vector", {1, 2}}};
TEST(DB, recovery) {
  fs::remove_all("db-test");
  auto pid = fork();
  ASSERT_GE(pid, 0);
  if (!pid) {
    DB d("db-test");
    d.run("CreateCollection", {{"name", "x"}, {"dimension", 2}});
    for (int i = 0; i < 100; i++)
      d.run("Upsert", row);
    d.run("Upsert", {{"name", "x"}, {"id", "b"}, {"vector", {2, 1}}});
    _exit(0);
  }
  int status;
  waitpid(pid, &status, 0);
  ASSERT_EQ(status, 0);
  ASSERT_TRUE(fs::exists("db-test/snapshot"));
  ofstream("db-test/temp") << "broken";
  ofstream("db-test/wal", ios::app) << "tail";
  {
    DB d("db-test");
    EXPECT_EQ(d.run("GetCollectionStats", row)["count"], 2);
    EXPECT_THROW(d.run("Insert", row), Conflict);
    d.run("DeleteVector", row);
  }
  DB d("db-test");
  EXPECT_THROW(d.run("GetVector", row), Missing);
  d.run("DeleteCollection", row);
  EXPECT_TRUE(d.run("ListCollections", J::object()).empty());
}
TEST(DB, concurrency) {
  fs::remove_all("db-par");
  DB d("db-par");
  d.run("CreateCollection", {{"name", "x"}, {"dimension", 2}});
  thread writer([&] {
    for (int i = 0; i < 30; i++)
      d.run("Upsert", row);
  });
  for (int i = 0; i < 100; i++)
    d.run("Search", row);
  writer.join();
  EXPECT_EQ(d.run("GetVector", row)["id"], "a");
}
TEST(DB, ChecksumAndAtomicValidation) {
  fs::remove_all("db-crc");
  {
    DB d("db-crc");
    d.run("CreateCollection", {{"name", "x"}, {"dimension", 2}});
    auto bad = row;
    bad["id"] = "b";
    bad["vector"] = {0, 0};
    EXPECT_THROW(d.run("BatchUpsert",
                       {{"name", "x"}, {"records", J::array({row, bad})}}),
                 invalid_argument);
    EXPECT_EQ(d.run("GetCollectionStats", row)["count"], 0);
    d.run("Upsert", row);
  }
  fstream f("db-crc/wal", ios::binary | ios::in | ios::out);
  f.seekp(-1, ios::end);
  f.put('!');
  f.close();
  DB d("db-crc");
  EXPECT_EQ(d.run("GetCollectionStats", row)["count"], 0);
  d.run("Upsert", row);
  EXPECT_EQ(d.run("GetVector", row)["vector"], row["vector"]);
}
