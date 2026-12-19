#include <stdint.h>
#include "ow_core.h"
#include "ds18b20.h"
#include "ow_port_stm32.h"

#define MAX_SENSORS 8U

static void print_hex8(uint8_t val) {
    const char hex[] = "0123456789ABCDEF";
    char buf[3] = { hex[(val >> 4U) & 0x0FU], hex[val & 0x0FU], '\0' };
    usart2_print(buf);
}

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
    const ow_bus_t *bus = OW_Port_STM32_Init();

    usart2_print("\r\n--- Nucleo-F446RE 1-Wire Master (180 MHz) ---\r\n");

    uint8_t roms[MAX_SENSORS][8];
    uint8_t count = 0U;
    ow_search_t search;
    OW_SearchInit(&search);

    while ((count < MAX_SENSORS) && OW_SearchNext(bus, &search)) {
        for (uint8_t i = 0U; i < 8U; i++) {
            roms[count][i] = search.rom_no[i];
        }
        usart2_print("Found ROM: ");
        for (uint8_t i = 0U; i < 8U; i++) {
            print_hex8(roms[count][i]);
            if (i < 7U) usart2_print(":");
        }
        usart2_print(" [CRC OK]\r\n");
        count++;
    }

    if (count == 0U) {
        usart2_print("No 1-Wire devices detected on PA8!\r\n");
    }

    while (1) {
        if (count > 0U && DS18B20_StartConversionAll(bus) == DS18B20_OK) {
            delay_ms(750U);
            for (uint8_t i = 0U; i < count; i++) {
                int32_t temp_mc = 0;
                if (DS18B20_ReadTempMilliC(bus, roms[i], &temp_mc) == DS18B20_OK) {
                    usart2_print("Sensor -> ");
                    print_temp_mc(temp_mc);
                    usart2_print(" C\r\n");
                } else {
                    usart2_print("Sensor -> CRC/Read Error\r\n");
                }
            }
        }
        delay_ms(1250U);
    }
}
