#include <stdint.h>
#include "ow_core.h"
#include "ds18b20.h"
#include "ow_port_stm32.h"
#include "ow_port_usart.h"

static void print_temp_mc(int32_t temp_mc) {
    char buf[16];
    uint32_t idx = 0U;
    if (temp_mc < 0) {
        buf[idx++] = '-';
        temp_mc = -temp_mc;
    }
    uint32_t whole = (uint32_t)(temp_mc / 1000);
    uint32_t frac  = (uint32_t)(temp_mc % 1000);

    char rev[8];
    uint32_t r = 0U;
    do {
        rev[r++] = (char)('0' + (whole % 10U));
        whole /= 10U;
    } while (whole > 0U);
    while (r > 0U) {
        buf[idx++] = rev[--r];
    }

    buf[idx++] = '.';
    buf[idx++] = (char)('0' + ((frac / 100U) % 10U));
    buf[idx++] = (char)('0' + ((frac / 10U) % 10U));
    buf[idx++] = (char)('0' + (frac % 10U));
    buf[idx]   = '\0';
    usart2_print(buf);
}

int main(void) {
    system_clock_180mhz_init();
    usart2_init_115200();
    OW_USART_Init();

    usart2_print("\r\n--- Nucleo-F446RE 1-Wire via USART1 Half-Duplex (PA9) ---\r\n");

    while (1) {
        if (!OW_USART_Reset()) {
            usart2_print("No DS18B20 presence on PA9!\r\n");
            delay_ms(1000U);
            continue;
        }

        OW_USART_WriteByte(OW_CMD_SKIP_ROM);
        OW_USART_WriteByte(DS18B20_CMD_CONVERT_T);
        delay_ms(750U);

        if (OW_USART_Reset()) {
            OW_USART_WriteByte(OW_CMD_SKIP_ROM);
            OW_USART_WriteByte(DS18B20_CMD_READ_SCRATCHPAD);

            uint8_t sp[9];
            for (uint8_t i = 0U; i < 9U; i++) {
                sp[i] = OW_USART_ReadByte();
            }

            if (OW_CRC8(sp, 9U) == 0U) {
                int16_t raw = (int16_t)(((uint16_t)sp[1] << 8U) | sp[0]);
                int32_t temp_mc = ((int32_t)raw * 1000) / 16;
                usart2_print("USART1 Sensor -> ");
                print_temp_mc(temp_mc);
                usart2_print(" C [CRC OK]\r\n");
            } else {
                usart2_print("CRC Error!\r\n");
            }
        }
        delay_ms(1250U);
    }
}
