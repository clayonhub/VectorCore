import json, random, sys, subprocess, uuid, statistics, math
from time import perf_counter, sleep
from pathlib import Path
sys.path.insert(0,"scripts")
from e2e import call

n=int(sys.argv[1]) if len(sys.argv)>1 else 1000
rng=random.Random(42)
def vector():
    return [rng.gauss(0,1) for _ in range(32)]
name="bench"+uuid.uuid4().hex
base="/"+name
cmd=["docker","compose"]
if "--distributed" in sys.argv:
    cmd+=["-f","docker-compose.yml","-f","docker-compose.distributed.yml"]
def compose(*args):
    return subprocess.check_output(cmd+list(args),text=True).strip()
report=dict(size=n,seed=42,dimensions=32,queries=50,k=10,ef=64,
            cpu=next(s.split(":")[1].strip() for s in open("/proc/cpuinfo") if s.startswith("model name")),
            ram=open("/proc/meminfo").readline().strip())
call("",dict(name=name,dimension=32))
try:
    elapsed=0
    for i in range(0,n,100):
        rows=[dict(id=str(j),vector=vector()) for j in range(i,min(i+100,n))]
        start=perf_counter()
        call(base+"/batch",dict(records=rows))
        elapsed+=perf_counter()-start
    report.update(index_and_write_s=elapsed,inserts_per_s=n/elapsed)
    report["nodes"]=len(call(base)["nodes"])
    services=["node"]+(["second"] if report["nodes"]==2 else [])
    report["container_memory_bytes"]=[int(compose("exec","-T",s,"cat","/sys/fs/cgroup/memory.current")) for s in services]
    if "--restart" in sys.argv:
        t=perf_counter()
        compose("restart",*services)
        for attempt in range(120):
            try:
                assert call(base)["count"]==n
                break
            except Exception:
                sleep(.25)
        else:
            raise RuntimeError("recovery failed")
        report["restart_until_read_s"]=perf_counter()-t
    queries=[vector() for _ in range(50)]
    refs=[]
    for mode in ["exact","hnsw"]:
        times=[]
        recall=[]
        for i,v in enumerate(queries):
            sleep(.012)
            t=perf_counter()
            result=call(base+"/search",dict(vector=v,top_k=10,mode=mode,ef_search=64))
            times.append((perf_counter()-t)*1000)
            ids={x["id"] for x in result["results"]}
            if mode=="exact":
                refs.append(ids)
            recall.append(len(ids & refs[i])/10)
        times.sort()
        report[mode]=dict(qps_without_pacing=1000/statistics.mean(times),recall_at_10=statistics.mean(recall),
                          **{"p%d_ms"%p:times[math.ceil(p*.5)-1] for p in (50,95,99)})
    print(json.dumps(report,indent=2))
    path=Path("frontend/public/results.json")
    path.parent.mkdir(exist_ok=True)
    old=json.loads(path.read_text()) if path.exists() else {}
    old[f"{n} vectors / {report['nodes']} nodes"]=report
    path.write_text(json.dumps(old,indent=2))
finally:
    call(base,method="DELETE")
