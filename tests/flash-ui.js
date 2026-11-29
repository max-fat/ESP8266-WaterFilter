const fs=require('fs'),vm=require('vm'),assert=require('assert');
const source=fs.readFileSync('docs/flash-ui.js','utf8');
const html=fs.readFileSync('docs/index.html','utf8');
assert(!html.includes('esp-web-install-button'));
assert(html.includes('js/flasher.js') && html.includes('flash-ui.js'));
assert(fs.existsSync('docs/firmware.bin'));
function make({supported=true, valid=true, failDownload=false, useFile=false}={}) {
  const elements={};function el(id){return elements[id] ||= {disabled:false,value:id==='flashBaud'?'115200':0,files:[],textContent:'',hidden:true,addEventListener(name,fn){this[name]=fn}};}
  const doc={getElementById:el,currentScript:{src:'https://example.test/ESP8266-WaterFilter/docs/flash-ui.js'}};
  let calls=[], image=new Uint8Array(40000);image[0]=valid?0xe9:0;image[3]=0x40;
  if(useFile)el('flashFile').files=[{arrayBuffer:async()=>image.buffer}];
  const ctx={document:doc,URL,Uint8Array,Number,String,Promise,
    navigator:supported?{serial:{requestPort(){calls.push('requestPort');return Promise.resolve('port');}}}:{},
    window:{isSecureContext:true,EspFlasher:{md5:()=> 'md5', flash:async o=>{calls.push('flash');assert.equal(o.port,'port');o.onProgress(1,2)}}},
    fetch:async url=>{calls.push('fetch:'+url);if(failDownload)return {ok:false,status:404};return {ok:true,arrayBuffer:async()=>image.buffer};}};
  vm.createContext(ctx);vm.runInContext(source,ctx);return {el,calls};
}
const wait=()=>new Promise(r=>setTimeout(r,10));
(async()=>{
  let a=make();a.el('flashButton').click();assert.deepStrictEqual(a.calls,['requestPort']);await wait();
  assert.deepStrictEqual(a.calls,['requestPort','fetch:https://example.test/ESP8266-WaterFilter/docs/firmware.bin','flash']);
  assert.match(a.el('flashStatus').textContent,/записана и проверена/);assert.equal(a.el('flashProgress').value,100);
  a=make({valid:false});a.el('flashButton').click();await wait();assert(!a.calls.includes('flash'));assert.match(a.el('flashStatus').textContent,/не похож/);
  a=make({failDownload:true});a.el('flashButton').click();await wait();assert.match(a.el('flashStatus').textContent,/HTTP 404/);assert(!a.calls.includes('flash'));
  a=make({useFile:true});a.el('flashButton').click();await wait();assert.deepStrictEqual(a.calls,['requestPort','flash']);
  a=make({supported:false});assert(a.el('flashButton').disabled);assert.match(a.el('flashStatus').textContent,/Web Serial/);
  console.log('USB installer URL, port, image validation and error tests passed');
})().catch(e=>{console.error(e);process.exitCode=1});
