#ifndef DS18B20_H
#define DS18B20_H

#include "ow_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DS18B20_FAMILY_CODE         0x28U
#define DS18B20_CMD_CONVERT_T       0x44U
#define DS18B20_CMD_READ_SCRATCHPAD 0xBEU
#define DS18B20_CMD_WRITE_SCRATCHPAD 0x4EU
#define DS18B20_SCRATCHPAD_LEN      9U

typedef enum {
    DS18B20_OK = 0,
    DS18B20_ERR_NO_PRESENCE,
    DS18B20_ERR_CRC_MISMATCH,
    DS18B20_ERR_INVALID_FAMILY
} ds18b20_status_t;

/* Trigger simultaneous temperature conversion on all sensors via Skip ROM (0xCC) */
ds18b20_status_t DS18B20_StartConversionAll(const ow_bus_t *bus);

/* Address a single sensor via Match ROM (0x55), read 9-byte scratchpad, verify CRC-8 */
ds18b20_status_t DS18B20_ReadTempMilliC(const ow_bus_t *bus, const uint8_t rom[8], int32_t *temp_mc);

#ifdef __cplusplus
}
#endif

#endif 