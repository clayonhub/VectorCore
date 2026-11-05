import React, { useState } from "react";
import { createRoot } from "react-dom/client";
import { Layers, ArrowRight, Search, Upload, RefreshCw } from "lucide-react";
import { Graph } from "./Graph";
import { chunks } from "./files";
import "./style.css";
const sample = [
  "A database restores committed writes after a crash by replaying its write-ahead log.",
  "A bounded heap keeps only the highest scoring vectors.",
  "The gateway routes vector IDs to shards using deterministic hashing.",
  "Embeddings represent text as points in a high-dimensional space.",
  "Snapshots shorten recovery by saving the state at a known log offset.",
];
const tabs = ["Overview", "Playground", "Dashboard", "Benchmarks"];
const api = import.meta.env.VITE_API || "http://localhost:8080";
function App() {
  const [tab, T] = useState(0),
    [key, K] = useState(
      location.hostname === "localhost" || location.hostname === "127.0.0.1"
        ? "vectorcore-local-demo-key"
        : "",
    ),
    [name, N] = useState("documents"),
    [query, Q] = useState("How do I recover after a crash?"),
    [k, B] = useState(3),
    [ef, E] = useState(32),
    [msg, M] = useState(""),
    [busy, W] = useState(false),
    [res, R] = useState<any[]>([]),
    [stats, S] = useState<any[]>([]),
    [sim, F] = useState(false),
    [bench, D] = useState<any>(null),
    [requests, A] = useState(""),
    [token, H] = useState("");
  async function call(path: string, data?: unknown, method?: string) {
    const r = await fetch(api + path, {
      method: method || (data ? "POST" : "GET"),
      headers: {
        Authorization: "Bearer " + key,
        "Content-Type": "application/json",
      },
      body: data ? JSON.stringify(data) : undefined,
    });
    if (!r.ok) throw Error(r.status + " " + r.statusText + " ? " + path);
    return path === "/metrics" ? r.text() : r.json();
  }
  async function run(f: () => Promise<void>) {
    if (busy) return;
    W(true);
    M("");
    try {
      await f();
    } catch (e) {
      M(String(e));
    } finally {
      W(false);
    }
  }
  const base = "/collections/" + encodeURIComponent(name);
  async function refresh() {
    const names = await call("/collections");
    S(await Promise.all(names.map((n: string) => call("/collections/" + n))));
    A(await call("/metrics"));
  }
  async function upload(texts: string[], source: string) {
    const { vectors, model } = await call("/embed", { texts });
    if (!(await call("/collections")).includes(name))
      await call("/collections", {
        name,
        dimension: 384,
        metric: "cosine",
        model,
      });
    if ((await call(base)).model !== model)
      throw Error("Use a new collection with this model");
    await call(base + "/batch", {
      records: texts.map((text, i) => ({
        id: source === "Sample" ? "sample-" + i : crypto.randomUUID(),
        vector: vectors[i],
        metadata: { text, source },
      })),
    });
    M("Indexed " + texts.length + " chunks in " + name);
  }
  async function search() {
    R([]);
    const { vectors, model } = await call("/embed", { texts: [query] });
    if ((await call(base)).model !== model)
      throw Error("Embedding model mismatch");
    const rows = [];
    for (const mode of ["exact", "hnsw"])
      rows.push(
        await call(base + "/search", {
          mode,
          vector: vectors[0],
          top_k: k,
          ef_search: ef,
        }),
      );
    R(rows);
  }
  function go(i: number) {
    T(i);
    M("");
    if (i === 2) run(refresh);
    if (i === 3)
      fetch("/results.json")
        .then((r) => r.json())
        .then(D)
        .catch(() => D(null));
  }
  return (
    <>
      <header>
        <button className="primary" onClick={() => go(0)}>
          <Layers /> VectorCore
        </button>
        <nav>
          {tabs.map((t, i) => (
            <button
              key={t}
              className={i === tab ? "active" : "bg-transparent"}
              onClick={() => go(i)}
            >
              {t}
            </button>
          ))}
        </nav>
      </header>
      <main>
        {tab === 0 ? (
          <>
            <section className="hero">
              <small>VECTORCORE / OPEN SOURCE ? C++17 + GO</small>
              <h1>
                Search by meaning.
                <br />
                Inspect every match.
              </h1>
              <p className="max-w-lg text-lg">
                Bring your vectors or index a document. Compare an exact scan
                with graph search across one or two storage nodes.
              </p>
              <button className="primary mt-6" onClick={() => go(1)}>
                Open playground <ArrowRight />
              </button>
            </section>
            <div className="grid2">
              <article>
                <small>01 / QUICK START</small>
                <h2>Run locally</h2>
                <pre>docker compose up --build</pre>
                <p>
                  Open the playground and index the sample, then compare both
                  rankings. For your own client, use the Python SDK.
                </p>
                <pre>
                  {
                    'from vectorcore import VectorCore\nvc = VectorCore("http://localhost:8080",\n    "vectorcore-local-demo-key")\nvc.create_collection("notes", 2, "cosine")\nvc.upsert("notes", "one", [1, 0])\nprint(vc.search("notes", [1, 0]))'
                  }
                </pre>
                <p>
                  <a href="/ARCHITECTURE.md">Architecture ?</a> ?{" "}
                  <a href="/openapi.json">OpenAPI ?</a> ?{" "}
                  <a href="/VECTORCORE_HANDBOOK.md">Handbook ?</a>
                </p>
                <hr />
                <h3>How a query travels</h3>
                <p>
                  MiniLM encodes text on CPU. Go checks the API key in
                  PostgreSQL and sends a gRPC request to each C++ shard. A heap
                  merges local rankings into one result.
                </p>
              </article>
              <Graph />
            </div>
          </>
        ) : (
          <>
            <div className="row justify-between">
              <h2>{tabs[tab]}</h2>
              <label>
                API key
                <input
                  type="password"
                  value={key}
                  onChange={(e) => {
                    K(e.target.value);
                    S([]);
                    R([]);
                    H("");
                    A("");
                  }}
                />
              </label>
            </div>
            {(busy || msg) && <p role="status">{busy ? "Working?" : msg}</p>}
            {tab === 1 && (
              <>
                <article>
                  <div className="row">
                    <label>
                      Collection
                      <input
                        value={name}
                        onChange={(e) => {
                          N(e.target.value);
                          R([]);
                        }}
                      />
                    </label>
                    <button onClick={() => run(() => upload(sample, "Sample"))}>
                      Index sample
                    </button>
                    <label className="cursor-pointer text-teal-800">
                      <Upload size={17} /> Add TXT or PDF
                      <input
                        className="hidden"
                        type="file"
                        accept=".txt,.pdf"
                        onChange={(e) => {
                          const file = e.target.files?.[0];
                          if (file)
                            run(async () =>
                              upload(await chunks(file), file.name),
                            );
                          e.target.value = "";
                        }}
                      />
                    </label>
                  </div>
                  <p>
                    512 KiB ? 12 pages ? 9,600 characters. Text is sent to the
                    embedding service and stored with each chunk.
                  </p>
                  <hr />
                  <div className="row">
                    <input
                      aria-label="Search"
                      className="grow"
                      value={query}
                      onChange={(e) => Q(e.target.value)}
                    />
                    <button className="primary" onClick={() => run(search)}>
                      <Search size={18} />
                      Compare
                    </button>
                  </div>
                  <div className="row mt-5">
                    <label>
                      Top K ? {k}
                      <input
                        type="range"
                        min="1"
                        max="20"
                        value={k}
                        onChange={(e) => B(+e.target.value)}
                      />
                    </label>
                    <label>
                      efSearch ? {ef}
                      <input
                        type="range"
                        min="1"
                        max="256"
                        value={ef}
                        onChange={(e) => E(+e.target.value)}
                      />
                    </label>
                  </div>
                </article>
                {res.length > 0 && (
                  <p>
                    Overlap ?{" "}
                    {
                      res[0].results.filter((a: any) =>
                        res[1].results.some((b: any) => a.id === b.id),
                      ).length
                    }{" "}
                    / {res[0].results.length} exact matches. Gateway time
                    excludes encoding.
                  </p>
                )}
                <div className="grid2">
                  {["Exact scan", "HNSW"].map((m, i) => (
                    <article key={m}>
                      <h2>{m}</h2>
                      {res[i] ? (
                        <>
                          <small>{res[i].ms.toFixed(2)} ms</small>
                          {res[i].results.map((x: any) => (
                            <section key={x.id}>
                              <hr />
                              <small>
                                {x.metadata.source} ? {x.id} /{" "}
                                {x.score.toFixed(4)}
                              </small>
                              <p>{x.metadata.text}</p>
                            </section>
                          ))}
                        </>
                      ) : (
                        <p>
                          Index the sample or upload a file, then select
                          Compare.
                        </p>
                      )}
                    </article>
                  ))}
                </div>
              </>
            )}
            {tab === 2 && (
              <>
                <div className="row">
                  <button onClick={() => run(refresh)}>
                    <RefreshCw size={16} />
                    Refresh
                  </button>
                  <small>{requests}</small>
                  <label>
                    <input
                      type="checkbox"
                      checked={sim}
                      onChange={() => F(!sim)}
                    />
                    Simulate shard 0 failure locally
                  </label>
                </div>
                {!stats.length && (
                  <p>
                    No collection stats loaded. Index a sample in Playground or
                    refresh.
                  </p>
                )}
                <div className="grid2">
                  {stats.map((s) => (
                    <article key={s.name}>
                      <h2>{s.name}</h2>
                      <p>
                        {s.count} vectors ? {s.vector_bytes} raw bytes ?{" "}
                        {s.dimension}D {s.metric}
                      </p>
                      <small>
                        M {s.m} / efConstruction {s.ef_construction}
                      </small>
                      <hr />
                      Gateway ? fan-out
                      {s.nodes.map((n: any) => (
                        <p key={n.shard}>
                          ? Shard {n.shard} ?{" "}
                          {sim && !n.shard
                            ? "simulated offline"
                            : "healthy ? " +
                              n.count +
                              " records ? stats " +
                              n.ms.toFixed(2) +
                              " ms"}
                        </p>
                      ))}
                      ?{" "}
                      {sim
                        ? "Simulation stops with 503"
                        : "Global top K via heap"}
                    </article>
                  ))}
                </div>
                <article>
                  <h3>API keys</h3>
                  <div className="row">
                    <button
                      onClick={() =>
                        run(async () =>
                          H(JSON.stringify(await call("/keys", {}))),
                        )
                      }
                    >
                      Generate key
                    </button>
                    <button
                      onClick={() =>
                        run(async () => {
                          const id = prompt("Generated key ID to revoke");
                          if (id) {
                            await call(
                              "/keys?id=" + encodeURIComponent(id),
                              undefined,
                              "DELETE",
                            );
                            H("Revoked if present");
                          }
                        })
                      }
                    >
                      Revoke by ID
                    </button>
                  </div>
                  <p>{token}</p>
                </article>
              </>
            )}
            {tab === 3 && (
              <article>
                {bench ? (
                  <pre>{JSON.stringify(bench, null, 2)}</pre>
                ) : (
                  <p>
                    No exported results. Run the benchmark suite and rebuild the
                    frontend.
                  </p>
                )}
              </article>
            )}
          </>
        )}
      </main>
    </>
  );
}
createRoot(document.getElementById("root")!).render(<App />);
