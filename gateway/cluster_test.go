package main

import "testing"

func TestMerge(t *testing.T) {
	if shard("a", 2) != 0 || shard("b", 2) != 1 {
		t.Fatal("placement")
	}
	h := merge([]any{[]any{Obj{"score": 1., "id": "a"}, Obj{"score": 3., "id": "b"}}, []any{Obj{"score": 3., "id": "c"}}}, 2)
	if h[0]["id"] != "c" || h[1]["id"] != "b" {
		t.Fatal(h)
	}
}
