from vectorcore import VectorCore, VectorError
from uuid import uuid4

c = VectorCore("http://localhost:8080","vectorcore-local-demo-key")
name = uuid4().hex
c.create_collection(name,2)
try:
    c.upsert(name,"a",[1,0],{"title":"test"})
    c.batch_upsert(name,[{"id":"b","vector":[0,1]}])
    assert c.search(name,[1,0])[0]["metadata"]["title"]=="test"
    assert c.get(name,"b")["vector"]==[0,1]
    c.delete(name,"b")
    try:
        c.get(name,"b")
    except VectorError as e:
        assert e.status==404
    else:
        raise AssertionError("missing error")
finally:
    c.delete_collection(name)
    c.close()
print("SDK passed")
