const fs = require('fs'), vm = require('vm'), assert = require('assert');
const html = fs.readFileSync('src/web.h', 'utf8');
const js = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const elements = {};
function element(id) {
  if (!elements[id]) {
    let value='';
    elements[id]={get value(){return value},set value(v){value=String(v)},textContent:'',innerHTML:'',style:{},classList:{toggle(){}}, clientWidth:600,
      getContext(){return {scale(){},clearRect(){},fillText(){},fillRect(){}};}};
  }
  return elements[id];
}
const document={getElementById:element,querySelectorAll:()=>[]};
const sandbox={document,console,Date,Math,String,Number,Object,Array,JSON,RegExp,Error,Promise,
  devicePixelRatio:1,setInterval(){},setTimeout(){},clearTimeout(){},fetch:()=>new Promise(()=>{}),confirm:()=>true};
vm.createContext(sandbox);vm.runInContext(js,sandbox);
vm.runInContext(`state={epoch:1700000000,now:'',ap:false,day0:0,day1:0,batteryVoltage:3,adcVoltage:.7,externalPower:true,fsOK:true,
  fw:'1.2.3',filters:[],calibration:[{active:false,pulses:0},{active:false,pulses:0}],ppl0:450,ppl1:600};render()`,sandbox);
assert.equal(element('deviceVersion').textContent,'1.2.3');
assert.equal(element('calValue0').value,'450');assert.equal(element('calValue1').value,'600');
let apHidden; element('apnote').classList.toggle=(name,hidden)=>{if(name==='hidden')apHidden=hidden};
vm.runInContext('state.ap=true;render()',sandbox);assert.equal(apHidden,false);
vm.runInContext('state.ap=false;render()',sandbox);assert.equal(apHidden,true);
assert(!html.includes('Первое подключение:'));
element('calValue0').value='123.45';vm.runInContext('calEdited[0]=true; render()',sandbox);
assert.equal(element('calValue0').value,'123.45','refresh must not erase unfinished input');
const sent=[];sandbox.post=async(url,body)=>{sent.push(JSON.parse(JSON.stringify(body)));vm.runInContext(`state.ppl${body.index}=${body.value}`,sandbox);};
sandbox.refresh=async()=>{sandbox.render()};
(async()=>{
  await sandbox.saveCalibration(0);assert.deepStrictEqual(sent[0],{index:0,action:'manual',value:123.45});
  assert.equal(element('calValue0').value,'123.45');
  element('calValue1').value='0.5';await sandbox.saveCalibration(1);assert.deepStrictEqual(sent[1],{index:1,action:'manual',value:0.5});
  for(const value of ['', '0','-1','0.0001','1000001','NaN']) {element('calValue0').value=value;await sandbox.saveCalibration(0);assert.equal(sent.length,2,'invalid value must not be sent');}
  console.log('Manual calibration UI validation and edit preservation tests passed');
})().catch(e=>{console.error(e);process.exitCode=1});
