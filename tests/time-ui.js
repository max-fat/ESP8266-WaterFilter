const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync('src/web.h','utf8');const js=html.match(/<script>([\s\S]*?)<\/script>/)[1];
const els={};function el(id){if(!els[id]){let value='';els[id]={get value(){return value},set value(x){value=String(x)},textContent:'',innerHTML:'',hidden:false,style:{},classList:{toggle(){}},clientWidth:600,getContext(){return {scale(){},clearRect(){},fillText(){},fillRect(){}}}};}return els[id]}
const document={getElementById:el,querySelectorAll:()=>[]};
const ctx={document,console,Date,Math,String,Number,Object,Array,JSON,RegExp,Error,Promise,devicePixelRatio:1,setInterval(){},setTimeout(){},clearTimeout(){},fetch:()=>new Promise(()=>{}),confirm:()=>true};
vm.createContext(ctx);vm.runInContext(js,ctx);
vm.runInContext(`state={fw:'1.0.4',epoch:1730000000,now:'2025-06-01 15:30:00',tz:'MSK-3',ap:false,day0:0,day1:0,batteryVoltage:3,adcVoltage:.7,externalPower:true,fsOK:true,filters:[],calibration:[{active:false,pulses:0},{active:false,pulses:0}],ppl0:450,ppl1:600};render()`,ctx);
assert.equal(el('zoneChoice').value,'MSK-3');assert.equal(el('tz').value,'MSK-3');assert.equal(el('tzAdvanced').hidden,true);
assert(el('zoneChoice').innerHTML.includes('MSK+1 (UTC+4)'));assert(el('zoneChoice').innerHTML.includes('MSK-3 (UTC+0)'));assert(el('zoneChoice').innerHTML.includes('с летним временем'));
assert.equal(el('manualTime').value,'2025-06-01T15:30');el('manualTime').value='2026-01-02T03:04';el('manualTime').oninput();ctx.render();assert.equal(el('manualTime').value,'2026-01-02T03:04');
const calls=[];ctx.post=async(url,body)=>{calls.push({url,body:JSON.parse(JSON.stringify(body))});if(url==='/api/timezone')vm.runInContext(`state.tz=${JSON.stringify(body.tz)}`,ctx)};ctx.refresh=async()=>{};
(async()=>{
  el('zoneChoice').value='UTC-4';el('zoneChoice').onchange();assert.equal(el('tz').value,'UTC-4');assert.equal(el('tzAdvanced').hidden,true);
  await el('setManualTime').onclick();assert.equal(calls.length,0);assert.match(el('toast').textContent,/Сначала сохраните/);
  await el('saveTimezone').onclick();assert.deepEqual(calls[0],{url:'/api/timezone',body:{tz:'UTC-4'}});
  await el('setManualTime').onclick();assert.deepEqual(calls[1],{url:'/api/time',body:{local:'2026-01-02T03:04'}});
  el('zoneChoice').value='custom';el('zoneChoice').onchange();assert.equal(el('tzAdvanced').hidden,false);
  el('tz').value='CET-1CEST,M3.5.0,M10.5.0/3';await el('saveTimezone').onclick();assert.equal(calls[2].body.tz,el('tz').value);
  el('zoneChoice').value='UTC-5';el('zoneChoice').onchange();el('scale').value='3';el('sleep').value='0';for(let i=0;i<6;i++){el('name'+i).value='Фильтр';el('limit'+i).value='1000'}
  await el('saveSettings').onclick();assert.equal(calls.at(-1).url,'/api/settings');assert(!('tz' in calls.at(-1).body),'unconfirmed zone must not be saved by other settings');
  const oldCount=calls.length;el('manualTime').value='invalid';await el('setManualTime').onclick();assert.equal(calls.length,oldCount);
  await el('syncTime').onclick();assert.equal(calls.at(-1).url,'/api/time');assert(Number.isInteger(calls.at(-1).body.epoch));
  console.log('Timezone and manual time UI tests passed');
})().catch(e=>{console.error(e);process.exitCode=1});
