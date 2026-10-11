import json,urllib.request as http,urllib.error
root="http://localhost:8080"
demo="vectorcore-local-demo-key"
def request(path,key=demo,method="GET",body=None,status=200):
    req=http.Request(root+path,body,{"Authorization":"Bearer "+key},method=method)
    try:
        res=http.urlopen(req)
    except urllib.error.HTTPError as exc:
        res=exc
    assert res.status==status,(path,res.status)
    return json.load(res)
request("/collections","invalid",status=401)
request("/collections",method="POST",body=b"x"*(2**21+1),status=413)
issued=request("/keys",method="POST")
request("/collections",issued["key"])
request("/keys?id="+str(issued["id"]),method="DELETE")
request("/collections",issued["key"],status=401)
print("key and body limits passed")

from uuid import uuid4
other="vectorcore-local-other-key"
name="scope"+uuid4().hex
path="/collections/"+name
def post(endpoint,obj,key=demo,status=200):
    return request(endpoint,key,"POST",json.dumps(obj).encode(),status)
for key in (demo,other):
    post("/collections",{"name":name,"dimension":2},key)
try:
    for key,value in ((demo,1),(other,-1)):
        post(path+"/vectors",{"id":"same","vector":[value,0]},key)
    assert request(path+"/vectors/same")["vector"]==[1,0]
    assert request(path+"/vectors/same",other)["vector"]==[-1,0]
    request(path,other,"DELETE")
    assert request(path)["count"]==1
finally:
    request(path,method="DELETE")

created=[]
try:
    remaining=8-len(request("/collections"))
    for i in range(remaining):
        temp="quota"+uuid4().hex
        post("/collections",dict(name=temp,dimension=1))
        created.append(temp)
    post("/collections",dict(name="overflow"+uuid4().hex,dimension=1),status=429)
finally:
    for temp in created:
        request("/collections/"+temp,method="DELETE")
print("same-name isolation and collection quota passed")
