#include "ds18b20.h"

ds18b20_status_t DS18B20_StartConversionAll(const ow_bus_t *bus) {
    if (!OW_Reset(bus)) {
        return DS18B20_ERR_NO_PRESENCE;
    }
    OW_SkipROM(bus);
    OW_WriteByte(bus, DS18B20_CMD_CONVERT_T);
    return DS18B20_OK;
}

ds18b20_status_t DS18B20_ReadTempMilliC(const ow_bus_t *bus, const uint8_t rom[8], int32_t *temp_mc) {
    uint8_t scratchpad[DS18B20_SCRATCHPAD_LEN];

    if (rom[0] != DS18B20_FAMILY_CODE) {
        return DS18B20_ERR_INVALID_FAMILY;
    }

    if (!OW_Reset(bus)) {
        return DS18B20_ERR_NO_PRESENCE;
    }

    OW_MatchROM(bus, rom);
    OW_WriteByte(bus, DS18B20_CMD_READ_SCRATCHPAD);

    for (uint8_t i = 0; i < DS18B20_SCRATCHPAD_LEN; i++) {
        scratchpad[i] = OW_ReadByte(bus);
    }

    /* Validate all 9 bytes (bytes 0..7 + byte 8 CRC) */
    if (OW_CRC8(scratchpad, DS18B20_SCRATCHPAD_LEN) != 0U) {
        return DS18B20_ERR_CRC_MISMATCH;
    }

    /* Combine LSB (byte 0) and MSB (byte 1) into signed 16-bit Q12.4 value */
    int16_t raw = (int16_t)(((uint16_t)scratchpad[1] << 8U) | (uint16_t)scratchpad[0]);

    /* Convert 1/16 degC steps to exact milli-Celsius without float math */
    *temp_mc = ((int32_t)raw * 1000) / 16;
    return DS18B20_OK;
}