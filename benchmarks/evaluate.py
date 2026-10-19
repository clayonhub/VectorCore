import json, sys, time, uuid
sys.path.insert(0,"scripts")
from e2e import call

def metrics(ids, relevant):
    hits = [i+1 for i,x in enumerate(ids) if x in relevant]
    return dict(recall=len(hits)/len(relevant), precision=len(hits)/len(ids) if ids else 0,
                reciprocal_rank=1/hits[0] if hits else 0)

data = [
    ("A database writes a log to recover after crashes.", "How can I restore data after a failure?"),
    ("A kitten enjoys sleeping in a sunny window.", "Where does the cat nap?"),
    ("Bakers use yeast to make dough rise.", "What helps bread expand?"),
    ("Solar panels convert sunlight to electricity.", "How can we generate power from the sun?"),
]
if __name__=="__main__":
    from urllib.request import Request,urlopen
    def embed(texts):
        req=Request("http://127.0.0.1:8080/embed",json.dumps(dict(texts=texts)).encode(),{"Authorization":"Bearer vectorcore-local-demo-key"})
        return json.load(urlopen(req))
    docs=embed([d for d,q in data])
    assert all(len(v)==384 and abs(sum(x*x for x in v)-1)<1e-5 for v in docs["vectors"])
    name="eval"+uuid.uuid4().hex
    call("",dict(name=name,dimension=384,model=docs["model"]))
    try:
        t=time.perf_counter()
        call("/"+name+"/batch",dict(records=[dict(id=str(i),vector=v) for i,v in enumerate(docs["vectors"])]))
        report={"index_seconds":time.perf_counter()-t,"model":docs["model"]}
        for mode in ("exact","hnsw"):
            results=[]
            for i,(_,query) in enumerate(data):
                r=call("/"+name+"/search",dict(text=query,top_k=2,mode=mode))
                results.append(dict(**metrics([x["id"] for x in r["results"]],{str(i)}),ms=r["ms"]))
            report[mode]={k:sum(x[k] for x in results)/len(results) for k in results[0]}
        print(json.dumps(report,indent=2))
        assert report["exact"]["reciprocal_rank"]>=.75
    finally:
        call("/"+name,method="DELETE")
