import http from "k6/http";
import {check,sleep} from "k6";
export const options={vus:3,duration:"10s",thresholds:{checks:["rate==1"]}};
const base="http://127.0.0.1:8080/collections";
const config={headers:{Authorization:"Bearer vectorcore-local-demo-key","Content-Type":"application/json"}};
function post(path,obj){
 const r=http.post(base+path,JSON.stringify(obj),config);
 check(r,{"success":x=>x.status===200});
 return r;
}
export function setup(){
 const name="load"+Date.now();
 if(post("",{name,dimension:2}).status!==200)throw Error("setup");
 post("/"+name+"/vectors",{id:"a",vector:[1,0]});
 return "/"+name;
}
export default function(path){
 if(__VU===1)post(path+"/vectors",{id:"b",vector:[1,__ITER]});
 else post(path+"/search",{vector:[1,0]});
 sleep(.06);
}
export function teardown(path){http.del(base+path,null,config)}
