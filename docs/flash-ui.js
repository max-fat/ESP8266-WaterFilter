/* Web Serial installer. The flasher bundle and firmware are served by this site. */
(function () {
  'use strict';
  const button = document.getElementById('flashButton');
  const speed = document.getElementById('flashBaud');
  const file = document.getElementById('flashFile');
  const status = document.getElementById('flashStatus');
  const progress = document.getElementById('flashProgress');
  const logBox = document.getElementById('flashLog');
  const firmwareUrl = new URL('firmware.bin', document.currentScript.src).href;
  let busy = false;
  function say(s) { status.textContent = s; }
  function log(s) { logBox.hidden=false; logBox.textContent=(logBox.textContent + String(s) + '\n').slice(-16000); }
  if (!window.isSecureContext || !navigator.serial) {
    button.disabled=true;
    say('Для прошивки нужен HTTPS и браузер с Web Serial, например Chrome или Edge на компьютере.');
    return;
  }
  if (!window.EspFlasher) {
    button.disabled=true;
    say('Не загружен js/flasher.js. Проверьте публикацию сайта и обновите страницу.');
    return;
  }
  button.addEventListener('click', function () {
    if (busy) return;
    busy=true; button.disabled=true; progress.value=0; logBox.textContent='';logBox.hidden=true;
    say('Выберите USB-порт в окне браузера…');
    // Must be invoked synchronously during the click, before fetching anything.
    let selection;
    try { selection = navigator.serial.requestPort(); }
    catch(e) { selection = Promise.reject(e); }
    Promise.resolve(selection).then(async port => {
      say('Загружаем прошивку…');
      let buffer;
      if (file.files && file.files[0]) buffer = await file.files[0].arrayBuffer();
      else {
        const response=await fetch(firmwareUrl,{cache:'no-store'});
        if(!response.ok) throw new Error('Не удалось скачать firmware.bin: HTTP '+response.status+'. Адрес: '+firmwareUrl);
        buffer=await response.arrayBuffer();
      }
      const data=new Uint8Array(buffer);
      if(data.length<32768 || data.length>1048576 || data[0]!==0xe9 || (data[3]>>4)!==4) throw new Error('Файл не похож на прошивку ESP8266 для 4 МБ flash. Выберите подходящий firmware.bin.');
      log('Образ: '+data.length+' байт; MD5 '+window.EspFlasher.md5(data));
      say('Подключение к ESP8266…');
      await window.EspFlasher.flash({data,port,baudrate:Number(speed.value)||115200,onLog:log,
        onChip:chip=>log('Чип: '+chip), onProgress:(written,total)=>{progress.value=total?written/total*100:0;say('Запись: '+Math.round(progress.value)+'%');}});
      progress.value=100;say('Прошивка записана и проверена. Подключитесь к сети WaterFilter-Setup.');
    }).catch(error=>{
      const msg=error && error.name==='NotFoundError'?'Порт не выбран.':(error && error.message || String(error));
      say('Не удалось прошить: '+msg); log('Ошибка: '+msg);
    }).finally(()=>{busy=false;button.disabled=false;});
  });
})();
