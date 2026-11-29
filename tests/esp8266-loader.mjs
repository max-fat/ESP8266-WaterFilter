import assert from 'node:assert/strict';
import { ESPLoader } from 'esptool-js';
import { ESP8266ROM } from '../node_modules/esptool-js/lib/targets/esp8266.js';
import { WaterFilterLoader } from '../tools/flasher/src/esp8266-loader.mjs';

// Emulate ESP8266 SPI registers while executing the *real* esptool-js
// readFlashId()/runSpiflashCommand() code, with no physical serial device.
function fakeLoader(Loader, chipFactory = () => new ESP8266ROM()) {
  const logs = [], writes = [], regs = new Map();
  const terminal = { clean(){}, writeLine(line){logs.push(line)}, write(){} };
  const loader = new Loader({transport:{getInfo:()=> 'mock'}, baudrate:115200, terminal});
  loader.connect = async () => { loader.chip = chipFactory(); };
  loader.runStub = async () => { loader.IS_STUB = true; };
  loader.writeReg = async (addr, value) => { writes.push([addr,value]); regs.set(addr,value); };
  loader.readReg = async addr => {
    const base=0x60000200;
    if(addr===base) return 0; // SPI command completes immediately
    if(addr===base+0x40) return regs.get(base+0x20)===(23<<8) ? 0x164020 : 0;
    return regs.get(addr)||0;
  };
  return {loader, logs, writes};
}

const old = fakeLoader(ESPLoader);
await old.loader.detectChip();
assert.equal(await old.loader.readFlashId(),0,'unpatched library reproduces the ESP8266 bug');
assert(old.writes.some(([a,v])=>a===0x60000200 && v===23));

const fixed = fakeLoader(WaterFilterLoader);
await fixed.loader.detectChip();
assert.equal(fixed.loader.chip.SPI_MOSI_DLEN_OFFS,undefined);
assert.equal(fixed.loader.chip.SPI_MISO_DLEN_OFFS,undefined);
assert.equal(await fixed.loader.readFlashId(),0x164020);
assert.equal(await fixed.loader.detectFlashSize(),'4MB');
assert(fixed.writes.some(([a,v])=>a===0x60000220 && v===(23<<8)));
assert(!fixed.writes.some(([a,v])=>a===0x60000200 && v===23));

// main() itself must see the patch before its initial Flash ID check.
const full = fakeLoader(WaterFilterLoader);
full.loader.connect = async () => {
  full.loader.chip = new ESP8266ROM();
  Object.assign(full.loader.chip, {
    getChipDescription: async()=> 'ESP8266EX', getChipFeatures: async()=> 'WiFi',
    getCrystalFreq: async()=> 26, readMac: async()=> '00:00:00:00:00:00'
  });
};
assert.equal(await full.loader.main(),'ESP8266EX');
assert(full.logs.some(line=>line.includes('Flash ID: 164020')));
assert(!full.logs.some(line=>line.includes('Failed to communicate with the flash chip')));

// Do not change registers for other chips or a future fixed ESP8266 definition.
for (const chip of [
  {CHIP_NAME:'ESP32',SPI_MOSI_DLEN_OFFS:0,SPI_MISO_DLEN_OFFS:0},
  {CHIP_NAME:'ESP8266',SPI_MOSI_DLEN_OFFS:0x28,SPI_MISO_DLEN_OFFS:0x2c}
]) {
  const item=fakeLoader(WaterFilterLoader,()=>({...chip}));
  await item.loader.detectChip();
  assert.equal(item.loader.chip.SPI_MOSI_DLEN_OFFS,chip.SPI_MOSI_DLEN_OFFS);
  assert.equal(item.loader.chip.SPI_MISO_DLEN_OFFS,chip.SPI_MISO_DLEN_OFFS);
}
console.log('ESP8266 Flash ID register regression tests passed');
