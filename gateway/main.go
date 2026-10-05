package main

import (
	"bytes"
	"context"
	"crypto/rand"
	"crypto/sha256"
	"database/sql"
	_ "embed"
	"encoding/json"
	"fmt"
	_ "github.com/jackc/pgx/v5/stdlib"
	"golang.org/x/time/rate"
	"google.golang.org/grpc"
	"google.golang.org/grpc/codes"
	"google.golang.org/grpc/credentials/insecure"
	"google.golang.org/grpc/status"
	"io"
	"log"
	"log/slog"
	"net/http"
	"os"
	"os/signal"
	"regexp"
	"strings"
	"sync"
	"sync/atomic"
	"syscall"
	"time"
)

//go:embed 001.sql
var schema string
var db *sql.DB
var cluster Cluster
var slots = make(chan struct{}, 32)
var users sync.Map
var requests atomic.Uint64

type account struct {
	mu          sync.Mutex
	general, ai *rate.Limiter
}

var valid = regexp.MustCompile("^[a-zA-Z0-9_.-]{1,80}$")

func digest(s string) []byte { h := sha256.Sum256([]byte(s)); return h[:] }
func fail(w http.ResponseWriter, n int) {
	w.WriteHeader(n)
	json.NewEncoder(w).Encode(Obj{"error": http.StatusText(n), "status": n})
}
func send(w http.ResponseWriter, x any) { json.NewEncoder(w).Encode(x) }
func number(x any, lo, hi float64) bool {
	n, ok := x.(float64)
	return ok && n >= lo && n <= hi && n == float64(int(n))
}
func record(r Obj) bool {
	id, _ := r["id"].(string)
	v, _ := r["vector"].([]any)
	return valid.MatchString(id) && len(v) > 0 && len(v) <= 4096
}
func handler(w http.ResponseWriter, r *http.Request) {
	start := time.Now()
	requests.Add(1)
	defer func() { slog.Info("request", "method", r.Method, "ms", time.Since(start).Milliseconds()) }()
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	origin := r.Header.Get("Origin")
	if origin != "" && origin == os.Getenv("ORIGIN") {
		w.Header().Set("Access-Control-Allow-Origin", origin)
		w.Header().Set("Access-Control-Allow-Headers", "Authorization, Content-Type")
		w.Header().Set("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS")
		if r.Method == "OPTIONS" {
			w.WriteHeader(204)
			return
		}
	}
	ctx, cancel := context.WithTimeout(r.Context(), 20*time.Second)
	defer cancel()
	path := r.URL.Path
	if path == "/health" {
		send(w, Obj{"ok": true})
		return
	}
	select {
	case slots <- struct{}{}:
		defer func() { <-slots }()
	default:
		fail(w, 429)
		return
	}
	if path == "/ready" {
		_, e := cluster.call(ctx, "HealthCheck", Obj{})
		if e != nil || db.PingContext(ctx) != nil {
			fail(w, 503)
			return
		}
		send(w, Obj{"ok": true})
		return
	}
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
		w.Header().Set("Content-Type", "text/plain")
		fmt.Fprintf(w, "vectorcore_requests_total %d\n", requests.Load())
		return
	}
	if path == "/keys" && r.Method == "POST" {
		u.mu.Lock()
		defer u.mu.Unlock()
		k := rand.Text()
		var id int
		if db.QueryRowContext(ctx, "INSERT INTO keys(owner,digest) SELECT $1::bigint,$2 WHERE (SELECT count(*) FROM keys WHERE owner=$1::bigint)<10 RETURNING id", user, digest(k)).Scan(&id) != nil {
			fail(w, 409)
			return
		}
		send(w, Obj{"key": k, "id": id})
		return
	}
	if path == "/keys" && r.Method == "DELETE" {
		_, err := db.ExecContext(ctx, "DELETE FROM keys WHERE owner=$1 AND id=$2", user, r.URL.Query().Get("id"))
		if err != nil {
			fail(w, 400)
			return
		}
		send(w, Obj{"ok": true})
		return
	}
	q := Obj{}
	if r.Method == "POST" {
		b, e := io.ReadAll(http.MaxBytesReader(w, r.Body, 2<<20))
		if e != nil {
			fail(w, 413)
			return
		}
		if json.Unmarshal(b, &q) != nil || q == nil {
			fail(w, 400)
			return
		}
	}
	prefix := user + "_"
	parts := strings.Split(strings.Trim(path, "/"), "/")
	bad := func() { fail(w, 400) }
	if path == "/embed" && r.Method == "POST" {
		if !u.ai.Allow() {
			fail(w, 429)
			return
		}
		v, e := embed(ctx, q)
		if e != nil {
			fail(w, 422)
			return
		}
		send(w, v)
		return
	}
	if parts[0] != "collections" {
		fail(w, 404)
		return
	}
	name, _ := q["name"].(string)
	if len(parts) > 1 {
		name = parts[1]
	}
	if len(parts) > 1 || r.Method == "POST" {
		if !valid.MatchString(name) {
			bad()
			return
		}
	}
	q["name"] = prefix + name
	op := ""
	n := 0
	switch {
	case len(parts) == 1 && r.Method == "GET":
		op = "ListCollections"
		q = Obj{"prefix": prefix}
	case len(parts) == 1 && r.Method == "POST":
		if !number(q["dimension"], 1, 4096) || q["m"] != nil && !number(q["m"], 2, 64) || q["ef_construction"] != nil && !number(q["ef_construction"], 2, 1024) {
			bad()
			return
		}
		if model, ok := q["model"]; ok {
			s, validModel := model.(string)
			if !validModel || len(s) > 128 || len(s) == 0 {
				bad()
				return
			}
		}
		cfg := Obj{"name": prefix + name, "dimension": q["dimension"]}
		for _, k := range []string{"metric", "m", "ef_construction", "model"} {
			if v, ok := q[k]; ok {
				cfg[k] = v
			}
		}
		q = cfg
		op = "CreateCollection"
	case len(parts) == 2 && r.Method == "GET":
		op = "GetCollectionStats"
	case len(parts) == 2 && r.Method == "DELETE":
		op = "DeleteCollection"
	case len(parts) == 4 && parts[2] == "vectors" && valid.MatchString(parts[3]):
		q["id"] = parts[3]
		op = map[string]string{"GET": "GetVector", "DELETE": "DeleteVector"}[r.Method]
	case len(parts) == 3 && r.Method == "POST":
		switch parts[2] {
		case "vectors", "insert":
			if !record(q) {
				bad()
				return
			}
			op = "Upsert"
			if parts[2] == "insert" {
				op = "Insert"
			}
			n = 1
		case "batch":
			rows, _ := q["records"].([]any)
			n = len(rows)
			if n < 1 || n > 256 {
				bad()
				return
			}
			for _, x := range rows {
				v, _ := x.(Obj)
				if !record(v) {
					bad()
					return
				}
			}
			op = "BatchUpsert"
		case "search":
			if _, ok := q["top_k"]; !ok {
				q["top_k"] = float64(5)
			}
			if !number(q["top_k"], 1, 100) || q["ef_search"] != nil && !number(q["ef_search"], 1, 4096) {
				bad()
				return
			}
			if text, ok := q["text"].(string); ok {
				if !u.ai.Allow() {
					fail(w, 429)
					return
				}
				v, e := embed(ctx, Obj{"texts": []string{text}})
				if e != nil {
					fail(w, 422)
					return
				}
				stats, e := cluster.call(ctx, "GetCollectionStats", Obj{"name": prefix + name})
				if e != nil || stats.(Obj)["model"] != v["model"] {
					fail(w, 409)
					return
				}
				q["vector"] = v["vectors"].([]any)[0]
			}
			op = "Search"
		}
	}
	if op == "" {
		bad()
		return
	}
	if n > 0 || op == "CreateCollection" || strings.HasPrefix(op, "Delete") {
		u.mu.Lock()
		defer u.mu.Unlock()
		if op == "CreateCollection" {
			v, e := cluster.call(ctx, "ListCollections", Obj{"prefix": prefix})
			if e != nil {
				fail(w, 503)
				return
			}
			if len(v.([]string)) >= 8 {
				fail(w, 429)
				return
			}
		}
		if n > 0 {
			v, e := cluster.call(ctx, "GetCollectionStats", Obj{"name": prefix + name})
			if e != nil {
				rpcError(w, e)
				return
			}
			if v.(Obj)["count"].(float64)+float64(n) > 100000 {
				fail(w, 429)
				return
			}
		}
	}
	v, e := cluster.call(ctx, op, q)
	if e != nil {
		rpcError(w, e)
		return
	}
	if op == "GetCollectionStats" {
		v.(Obj)["name"] = name
	}
	if op == "Search" {
		v.(Obj)["ms"] = float64(time.Since(start).Microseconds()) / 1000
	}
	send(w, v)
}
func rpcError(w http.ResponseWriter, e error) {
	n := map[codes.Code]int{codes.NotFound: 404, codes.AlreadyExists: 409, codes.InvalidArgument: 400, codes.DeadlineExceeded: 504, codes.ResourceExhausted: 413}[status.Code(e)]
	if n == 0 {
		n = 503
	}
	fail(w, n)
}
func embed(ctx context.Context, q Obj) (Obj, error) {
	b, e := json.Marshal(q)
	if e != nil {
		return nil, e
	}
	req, e := http.NewRequestWithContext(ctx, "POST", os.Getenv("EMBED_URL")+"/embed", bytes.NewReader(b))
	if e != nil {
		return nil, e
	}
	req.Header.Set("Content-Type", "application/json")
	res, e := http.DefaultClient.Do(req)
	if e != nil {
		return nil, e
	}
	defer res.Body.Close()
	if res.StatusCode != 200 {
		return nil, fmt.Errorf("embedding")
	}
	var v Obj
	e = json.NewDecoder(res.Body).Decode(&v)
	return v, e
}
func main() {
	slog.SetDefault(slog.New(slog.NewJSONHandler(os.Stdout, nil)))
	var e error
	db, e = sql.Open("pgx", os.Getenv("DATABASE_URL"))
	if e != nil {
		log.Fatal("database")
	}
	db.SetMaxOpenConns(32)
	if _, e = db.Exec(schema); e != nil {
		log.Fatal(e)
	}
	for _, item := range strings.Split(os.Getenv("BOOTSTRAP"), ",") {
		name, key, ok := strings.Cut(item, "=")
		if !ok || len(key) < 20 || !valid.MatchString(name) {
			log.Fatal("bootstrap")
		}
		_, e = db.Exec("WITH a AS (INSERT INTO accounts(username) VALUES($1) ON CONFLICT(username) DO UPDATE SET username=excluded.username RETURNING id) INSERT INTO keys(owner,digest) SELECT id,$2 FROM a ON CONFLICT DO NOTHING", name, digest(key))
		if e != nil {
			log.Fatal(e)
		}
	}
	for _, addr := range strings.Split(os.Getenv("NODES"), ",") {
		c, e := grpc.NewClient(addr, grpc.WithTransportCredentials(insecure.NewCredentials()))
		if e != nil {
			log.Fatal(e)
		}
		cluster = append(cluster, c)
	}
	s := http.Server{Addr: ":8080", Handler: http.HandlerFunc(handler), ReadTimeout: 10 * time.Second, WriteTimeout: 30 * time.Second, IdleTimeout: 60 * time.Second, MaxHeaderBytes: 16384}
	stop := make(chan os.Signal, 1)
	signal.Notify(stop, syscall.SIGTERM, os.Interrupt)
	go func() {
		if e := s.ListenAndServe(); e != http.ErrServerClosed {
			log.Fatal(e)
		}
	}()
	<-stop
	ctx, cancel := context.WithTimeout(context.Background(), 25*time.Second)
	defer cancel()
	s.Shutdown(ctx)
}
