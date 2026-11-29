import { ESPLoader } from 'esptool-js';

// esptool-js 0.7.1 uses zero for registers absent on ESP8266, causing
// runSpiflashCommand() to take the ESP32 register path and read Flash ID as 0.
// Apply before main() performs its first flash ID read. Keep this workaround
// scoped to the affected ESP8266 definition; remove it when upstream is fixed.
// https://github.com/espressif/esptool-js/issues/278
export class WaterFilterLoader extends ESPLoader {
  async detectChip(...args) {
    const result = await super.detectChip(...args);
    const chip = this.chip;
    if (chip && chip.CHIP_NAME === 'ESP8266' &&
        chip.SPI_MOSI_DLEN_OFFS === 0 && chip.SPI_MISO_DLEN_OFFS === 0) {
      chip.SPI_MOSI_DLEN_OFFS = undefined;
      chip.SPI_MISO_DLEN_OFFS = undefined;
      this.info('ESP8266: исправлено чтение Flash ID');
    }
    return result;
  }
}
