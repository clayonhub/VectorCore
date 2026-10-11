import json, urllib.request as http, urllib.error
def call(path, body=None, key="demo", code=200, method=None):
    req=http.Request("http://127.0.0.1:8080/collections"+path,None if body is None else json.dumps(body).encode(),{"Authorization":"Bearer vectorcore-local-"+key+"-key"},method=method)
    try:
        res=http.urlopen(req)
    except urllib.error.HTTPError as exc:
        res=exc
    assert res.status==code,(path,res.status,res.read())
    return json.load(res)
if __name__=="__main__":
    import uuid
    name="test"+uuid.uuid4().hex
    base="/"+name
    call("",{"name":name,"dimension":2})
    call(base+"/batch",{"records":[{"id":"a","vector":[1,0]},{"id":"b","vector":[0,1]}]})
    stats=call(base)
    print(stats)
    assert stats["count"]==2
    for mode in ("exact","hnsw"):
        assert [x["id"] for x in call(base+"/search",{"vector":[1,0],"mode":mode})["results"]]==["a","b"]
    call(base+"/vectors/a",key="other",code=404)
    call(base,key="other",method="DELETE",code=404)
    call(base+"/search",{"vector":[1,0]},key="other",code=404)
    call(base+"/insert",{"id":"a","vector":[1,0]},code=409)
    call(base+"/vectors",{"id":"invalid","vector":[1]},code=400)
    call(base+"/vectors/a",method="DELETE")
    call(base,method="DELETE")
    print("passed")
