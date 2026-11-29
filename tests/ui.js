// Runs the actual embedded UI code in a small DOM mock; no hardware required.
const fs = require('fs'), vm = require('vm'), assert = require('assert');
const html = fs.readFileSync('src/web.h', 'utf8');
const js = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const elements = {};
function element(id) {
  return elements[id] ||= { value:'', textContent:'', innerHTML:'', style:{}, dataset:{}, classList:{toggle(){}},
    clientWidth:600, getContext(){return {scale(){},clearRect(){},fillText(){},fillRect(){}};} };
}
const document = { getElementById: element, querySelectorAll:()=>[] };
const sandbox = {document, console, Date, Math, String, Number, Object, Array, JSON, RegExp, Error, Promise,
  devicePixelRatio:1, setInterval(){}, setTimeout(){}, clearTimeout(){},
  fetch:()=>new Promise(()=>{}), confirm:()=>true};
vm.createContext(sandbox); vm.runInContext(js, sandbox);
vm.runInContext(`state={epoch:1700172800,filters:[]}; days=[
 {date:'20260101',drink:2,dist:3},{date:'20260115',drink:4,dist:1},
 {date:'20260201',drink:7,dist:2},{date:'20250101',drink:8,dist:0}];`, sandbox);
element('period').value='days'; element('month').value='2026-01'; sandbox.renderUsage();
assert.match(element('usageRows').innerHTML, /20260101<\/td><td>2\.00<\/td><td>3\.00/);
assert(!element('usageRows').innerHTML.includes('20260201'));
element('period').value='months'; element('year').value='2026'; sandbox.renderUsage();
assert.match(element('usageRows').innerHTML, /202601<\/td><td>6\.00<\/td><td>4\.00/);
element('period').value='years'; sandbox.renderUsage();
assert.match(element('usageRows').innerHTML, /2026<\/td><td>13\.00<\/td><td>6\.00/);
assert.match(sandbox.filterBar({name:'<img>',litres:12,limit:10,installed:1700000000},0,false), /остаток 0\.0%/);
assert(sandbox.filterBar({name:'<img>',litres:12,limit:10},0,false).includes('&lt;img&gt;'));
new vm.Script(fs.readFileSync('docs/index.html','utf8').match(/<script>([\s\S]*?)<\/script>/)[1]);
console.log('UI aggregation and escaping tests passed');
