const fs=require('fs'),vm=require('vm'),assert=require('assert');
class El {
  constructor(){this.value='';this.textContent='';this.disabled=false;this.children=[];this.files=[];this.style={};this.events={};}
  addEventListener(k,f){this.events[k]=f;}
  append(...items){this.children.push(...items);}
  querySelectorAll(){return this.children.flatMap(e=>e.children||[]).filter(e=>e.tag==='button');}
}
const el={};const element=id=>el[id]||(el[id]=new El());
const document={getElementById:element,createElement(tag){let e=new El();e.tag=tag;return e;}};
let boot=41,uploads=0,requests=[];
const fetch=async url=>{requests.push(url);if(url==='firmware.bin')return {ok:true,blob:async()=>({size:400000})};
  if(url.includes('192.168.1.7/')) return {ok:true,json:async()=>({app:'waterfilter',boot,fw:'1.0.0',name:'WaterFilter'})};
  if(url.includes('192.168.1.8/')) return {ok:true,json:async()=>({app:'autowatering'})};
  throw Error('unreachable');};
class XHR {constructor(){this.upload={};}open(method,url){this.url=url;}send(){assert.equal(this.url,'http://192.168.1.7/update');uploads++;boot++;this.status=200;this.responseText='OK';this.onload();}}
class Form {append(){}}
const sandbox={document,fetch,AbortController,XMLHttpRequest:XHR,FormData:Form,confirm:()=>true,
  setTimeout:(f,ms)=>setTimeout(f,ms===2500?1:ms),clearTimeout,console,Date,Promise,Array,Math};
vm.createContext(sandbox);vm.runInContext(fs.readFileSync('docs/scanner.js','utf8'),sandbox);
const wait=()=>new Promise(r=>setTimeout(r,20));
(async()=>{
 element('fleetNet').value='192.168.1';element('fleetScan').events.click();await wait();
 assert.equal(requests.length,254);assert.match(element('fleetStatus').textContent,/Найдено WaterFilter: 1/);
 assert.equal(element('fleetList').children.length,1);const row=element('fleetList').children[0];assert.match(row.children[0].textContent,/192\.168\.1\.7/);
 row.children[1].onclick();await wait();assert.equal(uploads,1);assert.match(element('fleetStatus').textContent,/Обновление завершено/);
 element('fleetNet').value='999.168.1';element('fleetScan').events.click();assert.match(element('fleetStatus').textContent,/корректную подсеть/);
 console.log('Scanner discovery, device filtering and OTA flow tests passed');
})().catch(err=>{console.error(err);process.exitCode=1});
