import json
spec={"openapi":"3.0.3","info":{"title":"VectorCore","version":"0.1.0"},
"servers":[{"url":"http://localhost:8080"}],"security":[{"apiKey":[]}],
"components":{"securitySchemes":{"apiKey":{"type":"http","scheme":"bearer"}}},"paths":{}}
def obj(props,required=()):
    return dict(type="object",properties=props,**({"required":list(required)} if required else {}))
def array(items,limit=4096):
    return dict(type="array",items=items,minItems=1,maxItems=limit)
def integer(lo,hi):
    return dict(type="integer",minimum=lo,maximum=hi)
string={"type":"string"}
identifier=dict(type="string",pattern="^[a-zA-Z0-9_.-]{1,80}$")
vec=array({"type":"number","format":"float"})
meta={"type":"object"}
record=obj(dict(id=identifier,vector=vec,metadata=meta),["id","vector"])
def add(method,path,summary,body=None,out=meta,public=False):
    parameters=[dict(name=k,**{"in":"path"},required=True,schema=identifier) for k in ("name","id") if "{"+k+"}" in path]
    if path=="/keys" and method=="delete":
        parameters.append(dict(name="id",**{"in":"query"},required=True,schema=integer(1,2147483647)))
    op=dict(summary=summary,parameters=parameters,responses={"200":{"description":"Success","content":{"application/json":{"schema":out}}},"default":{"description":"400 invalid, 401 unauthorized, 404 missing, 409 conflict, 413 size, 422 embedding, 429 quota, 503 unavailable, 504 deadline","content":{"application/json":{"schema":obj(dict(status=integer(400,599),error=string))}}}})
    if public:op["security"]=[]
    if body:op["requestBody"]={"required":True,"content":{"application/json":{"schema":body}}}
    spec["paths"].setdefault(path,{})[method]=op
for path in ("health","ready"):add("get","/"+path,path,public=True)
add("post","/keys","Issue API key",out=obj(dict(id=integer(1,2147483647),key=string)))
add("delete","/keys","Revoke API key")
add("post","/embed","CPU embeddings",obj(dict(texts=array(dict(type="string",minLength=1,maxLength=2000),16)),["texts"]),obj(dict(model=string,vectors=array(vec,16))))
add("get","/collections","List names",out={"type":"array","items":string})
add("post","/collections","Create",obj(dict(name=identifier,dimension=integer(1,4096),metric=dict(type="string",enum=["cosine","dot","euclidean"]),m=integer(2,64),ef_construction=integer(2,1024),model=string),["name","dimension"]))
p="/collections/{name}"
add("get",p,"Statistics")
add("delete",p,"Drop collection")
add("get",p+"/vectors/{id}","Fetch",out=record)
add("delete",p+"/vectors/{id}","Remove")
add("post",p+"/vectors","Upsert",record)
add("post",p+"/insert","Insert",record)
add("post",p+"/batch","Batch upsert",obj(dict(records=array(record,256)),["records"]))
add("post",p+"/search","Search by vector or compatible text",dict(**obj(dict(vector=vec,text=string,mode=dict(type="string",enum=["exact","hnsw"]),top_k=integer(1,100),ef_search=integer(1,4096))),anyOf=[{"required":["text"]},{"required":["vector"]}]),obj(dict(results={"type":"array","items":obj(dict(id=string,metadata=meta,score={"type":"number"}))},ms={"type":"number"})))
add("get","/metrics","Gateway counter")
spec["paths"]["/metrics"]["get"]["responses"]["200"]["content"]={"text/plain":{"schema":string}}
open("docs/openapi.json","w").write(json.dumps(spec,indent=2))
