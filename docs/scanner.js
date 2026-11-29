/* Browser-side discovery: parallel probes of /api/ident and selected-device OTA. */
(function () {
  'use strict';
  const net = document.getElementById('fleetNet');
  const scanButton = document.getElementById('fleetScan');
  const file = document.getElementById('fleetFile');
  const status = document.getElementById('fleetStatus');
  const progress = document.getElementById('fleetProgress');
  const list = document.getElementById('fleetList');
  let found = [], busy = false;
  function say(message) { status.textContent = message; }
  function targets(spec) {
    const s = spec.trim();
    const network = /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?::(\d{1,5}))?$/.exec(s);
    if (network) {
      if ([network[1],network[2],network[3]].some(x => +x > 255) || +(network[4] || 80) > 65535 || +(network[4] || 80) < 1) return [];
      const base = network.slice(1,4).join('.'), port = network[4] ? ':'+network[4] : '';
      return Array.from({length:254},(_,i)=>base+'.'+(i+1)+port);
    }
    const one = /^([a-zA-Z0-9.-]+)(?::(\d{1,5}))?$/.exec(s);
    if (!one || (one[2] && (+one[2] < 1 || +one[2] > 65535))) return [];
    if (/^[\d.]+$/.test(one[1]) && (!/^\d{1,3}(\.\d{1,3}){3}$/.test(one[1]) || one[1].split('.').some(x=>+x>255))) return [];
    return [s];
  }
  function setBusy(value) { busy=value; scanButton.disabled=value; list.querySelectorAll('button').forEach(b=>b.disabled=value); }
  async function identify(host, timeout=1800) {
    const ctl = new AbortController(), timer=setTimeout(()=>ctl.abort(),timeout);
    try {
      const r=await fetch('http://'+host+'/api/ident',{cache:'no-store',mode:'cors',signal:ctl.signal});
      if(!r.ok) return null;
      const j=await r.json(); return j.app==='waterfilter' ? j : null;
    } finally { clearTimeout(timer); }
  }
  function render() {
    list.textContent='';
    found.forEach(dev=>{
      const row=document.createElement('div'); row.style.cssText='padding:14px 0;border-bottom:1px solid #dcebe8';
      const text=document.createElement('span'); text.textContent=(dev.name||'WaterFilter')+' · '+dev.host+' · версия '+(dev.fw||'?')+' ';
      const button=document.createElement('button'); button.textContent='Обновить';button.disabled=busy;button.onclick=()=>update(dev);
      row.append(text,button);list.append(row);
    });
  }
  async function scan() {
    if(busy)return;
    const hosts=targets(net.value);if(!hosts.length){say('Укажите корректную подсеть или IP-адрес.');return;}
    setBusy(true);found=[];render();progress.value=0;let next=0,done=0;
    async function worker(){while(next<hosts.length){const host=hosts[next++];try{const dev=await identify(host);if(dev)found.push({...dev,host});}catch(e){}done++;progress.value=done/hosts.length*100;say('Поиск: '+done+' из '+hosts.length);}}
    try{await Promise.all(Array.from({length:Math.min(32,hosts.length)},()=>worker()));found.sort((a,b)=>a.host.localeCompare(b.host,undefined,{numeric:true}));say(found.length?'Найдено WaterFilter: '+found.length:'Устройства не найдены. Проверьте сеть и разрешения браузера; возможно, HTTPS → HTTP заблокирован.');}
    catch(e){say('Ошибка поиска: '+e.message);}finally{setBusy(false);render();}
  }
  function upload(dev,blob) {return new Promise((resolve,reject)=>{
    const xhr=new XMLHttpRequest(),form=new FormData();form.append('firmware',blob,'firmware.bin');
    xhr.open('POST','http://'+dev.host+'/update');xhr.timeout=180000;
    xhr.upload.onprogress=e=>{if(e.lengthComputable){progress.value=e.loaded/e.total*100;say('Передача: '+Math.round(progress.value)+'%');}};
    xhr.onload=()=>xhr.status===200&&xhr.responseText.trim()==='OK'?resolve():reject(new Error(xhr.responseText||'HTTP '+xhr.status));
    xhr.onerror=()=>reject(new Error('Нет связи или браузер заблокировал запрос'));xhr.ontimeout=()=>reject(new Error('Превышено время ожидания'));xhr.send(form);
  });}
  async function update(dev){
    if(busy||!confirm('Обновить '+dev.host+'? Не отключайте питание. Перед обновлением сохраните резервную копию.'))return;
    setBusy(true);progress.value=0;
    try{
      let blob=file.files[0];if(!blob){const r=await fetch('firmware.bin',{cache:'no-store'});if(!r.ok)throw Error('Файл прошивки не найден на странице');blob=await r.blob();}
      if(blob.size<32768)throw Error('Файл слишком мал для прошивки');say('Загружаем '+Math.round(blob.size/1024)+' КБ…');await upload(dev,blob);
      say('Прошивка принята. Ожидаем перезагрузку…');let fresh=null;const until=Date.now()+90000;
      while(Date.now()<until){await new Promise(r=>setTimeout(r,2500));try{let j=await identify(dev.host,2500);if(j&&j.boot!==dev.boot){fresh=j;break;}}catch(e){}}
      if(!fresh)throw Error('Устройство не подтвердило перезагрузку. Проверьте питание и адрес.');
      Object.assign(dev,fresh);say('Обновление завершено. Устройство перезагрузилось; версия '+(dev.fw||'?')+'.');
    }catch(e){say('Обновление не подтверждено: '+e.message+' Попробуйте через страницу самого контроллера.');}
    finally{setBusy(false);render();}
  }
  scanButton.addEventListener('click',scan);
})();
