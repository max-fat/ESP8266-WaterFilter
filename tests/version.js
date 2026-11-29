const fs=require('fs'),vm=require('vm'),assert=require('assert'),crypto=require('crypto');
const main=fs.readFileSync('src/main.cpp','utf8');
const header=fs.readFileSync('src/web.h','utf8');
const page=fs.readFileSync('docs/index.html','utf8');
const manifest=JSON.parse(fs.readFileSync('docs/manifest.json','utf8'));
const version=main.match(/const char \*FW_VERSION\s*=\s*"([^"]+)"/)[1];
assert.equal(version,manifest.version,'firmware and website version must match');
assert(/void sendStatus\(\)\{[^}]*d\[\"fw\"\]=FW_VERSION;/.test(main));
assert(main.includes('d["fw"]=FW_VERSION;'));
const info=fs.readFileSync('docs/build-info.txt','utf8');
const hash=crypto.createHash('sha256').update(fs.readFileSync('docs/firmware.bin')).digest('hex');
assert(info.includes(version) && info.includes(hash), 'build info must describe the committed firmware');
assert(header.includes('id="deviceVersion"') && header.includes("$('deviceVersion').textContent=state.fw"));
assert(page.includes('id="availableVersion"') && page.includes('src="version.js"'));
const js=fs.readFileSync('docs/version.js','utf8');
const wait=()=>new Promise(resolve=>setTimeout(resolve,0));
async function run(fetch) {
  const output={textContent:''},doc={getElementById:()=>output,currentScript:{src:'https://example.test/WaterFilter/docs/version.js'}};
  vm.runInNewContext(js,{document:doc,fetch,URL}); await wait(); return output.textContent;
}
(async()=>{
  assert.equal(await run(async url=>{assert.equal(url,'https://example.test/WaterFilter/docs/manifest.json');return {ok:true,json:async()=>manifest}}),version);
  assert.equal(await run(async()=>({ok:false,status:404})),'не удалось определить');
  assert.equal(await run(async()=>({ok:true,json:async()=>({version:''})})),'не удалось определить');
  console.log('Firmware version consistency and display tests passed');
})().catch(e=>{console.error(e);process.exitCode=1});
