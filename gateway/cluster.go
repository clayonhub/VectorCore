package main

import (
	"container/heap"
	"context"
	"encoding/json"
	"google.golang.org/grpc"
	"google.golang.org/grpc/codes"
	"google.golang.org/grpc/status"
	"hash/fnv"
	"time"
	"vectorcore/pb"
)

type Obj = map[string]any
type Cluster []*grpc.ClientConn
type hits []Obj

func (h hits) Len() int { return len(h) }
func (h hits) Less(i, j int) bool {
	a, b := h[i]["score"].(float64), h[j]["score"].(float64)
	return a < b || a == b && h[i]["id"].(string) < h[j]["id"].(string)
}
func (h hits) Swap(i, j int) { h[i], h[j] = h[j], h[i] }
func (h *hits) Push(x any)   { *h = append(*h, x.(Obj)) }
func (h *hits) Pop() any     { a := *h; x := a[len(a)-1]; *h = a[:len(a)-1]; return x }
func merge(parts []any, k int) hits {
	h := hits{}
	for _, part := range parts {
		for _, x := range part.([]any) {
			heap.Push(&h, x)
			if h.Len() > k {
				heap.Pop(&h)
			}
		}
	}
	out := make(hits, len(h))
	for i := len(out) - 1; i >= 0; i-- {
		out[i] = heap.Pop(&h).(Obj)
	}
	return out
}
func shard(id string, n int) int {
	h := fnv.New64a()
	h.Write([]byte(id))
	return int(h.Sum64() % uint64(n))
}
func (c Cluster) call(ctx context.Context, op string, q Obj) (any, error) {
	jobs := map[int]Obj{}
	switch op {
	case "GetVector", "DeleteVector", "Upsert", "Insert":
		jobs[shard(q["id"].(string), len(c))] = q
	case "BatchUpsert":
		for _, r := range q["records"].([]any) {
			i := shard(r.(Obj)["id"].(string), len(c))
			if jobs[i] == nil {
				jobs[i] = Obj{"name": q["name"], "records": []any{}}
			}
			jobs[i]["records"] = append(jobs[i]["records"].([]any), r)
		}
	default:
		for i := range c {
			jobs[i] = q
		}
	}
	type reply struct {
		i   int
		v   any
		err error
		ms  float64
	}
	ch := make(chan reply, len(jobs))
	for i, job := range jobs {
		go func() {
			t := time.Now()
			b, e := json.Marshal(job)
			var p pb.Payload
			var v any
			if e == nil {
				e = c[i].Invoke(ctx, "/vc.Engine/"+op, &pb.Payload{Json: b}, &p)
			}
			if e == nil {
				e = json.Unmarshal(p.Json, &v)
			}
			ch <- reply{i, v, e, float64(time.Since(t).Microseconds()) / 1000}
		}()
	}
	parts := make([]any, len(c))
	nodes := make([]Obj, len(c))
	var first any
	var failure error
	for range jobs {
		r := <-ch
		if r.err != nil {
			if failure == nil || status.Code(r.err) == codes.Unavailable {
				failure = r.err
			}
			continue
		}
		parts[r.i] = r.v
		first = r.v
		nodes[r.i] = Obj{"shard": r.i, "ms": r.ms, "healthy": true}
	}
	if failure != nil {
		return nil, failure
	}
	switch op {
	case "Search":
		return Obj{"results": merge(parts, int(q["top_k"].(float64))), "nodes": nodes}, nil
	case "GetCollectionStats":
		var count, size float64
		for i, x := range parts {
			a := x.(Obj)
			nodes[i]["count"] = a["count"]
			count += a["count"].(float64)
			size += a["vector_bytes"].(float64)
		}
		a := first.(Obj)
		a["nodes"] = nodes
		a["count"] = count
		a["vector_bytes"] = size
		return a, nil
	case "ListCollections":
		seen := map[string]bool{}
		names := []string{}
		for _, x := range parts {
			for _, n := range x.([]any) {
				s := n.(string)
				if !seen[s] {
					names = append(names, s[len(q["prefix"].(string)):])
					seen[s] = true
				}
			}
		}
		return names, nil
	}
	return first, nil
}
