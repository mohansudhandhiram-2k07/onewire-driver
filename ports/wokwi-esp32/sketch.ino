#include "ow_core.h"
#include <Arduino.h>

static constexpr uint8_t OW_PIN = 4;
static portMUX_TYPE ow_mux = portMUX_INITIALIZER_UNLOCKED;

static void esp32_drive_low(void *ctx) {
  (void)ctx;
  digitalWrite(OW_PIN, LOW);
}

static void esp32_release(void *ctx) {
  (void)ctx;
  digitalWrite(OW_PIN, HIGH); 
}

static uint8_t esp32_read_line(void *ctx) {
  (void)ctx;
  return (uint8_t)digitalRead(OW_PIN);
}

static void esp32_delay_us(uint32_t us, void *ctx) {
  (void)ctx;
  delayMicroseconds(us);
}

static void esp32_irq_lock(void *ctx) {
  (void)ctx;
  portENTER_CRITICAL(&ow_mux);
}

static void esp32_irq_unlock(void *ctx) {
  (void)ctx;
  portEXIT_CRITICAL(&ow_mux);
}

static const ow_bus_t ow_bus = {.drive_low = esp32_drive_low,
                                .release = esp32_release,
                                .read_line = esp32_read_line,
                                .delay_us = esp32_delay_us,
                                .irq_lock = esp32_irq_lock,
                                .irq_unlock = esp32_irq_unlock,
                                .ctx = nullptr};

void setup() {
  Serial.begin(115200);
  pinMode(OW_PIN, OUTPUT_OPEN_DRAIN);
  digitalWrite(OW_PIN, HIGH);
  delay(200);
  Serial.println("\n--- 1-Wire Multi-Drop Search ROM (0xF0) ---");
  Serial.printf("Reset Presence Detect: %s\n",
                OW_Reset(&ow_bus) ? "TRUE" : "FALSE");
  ow_search_t search;
  OW_SearchInit(&search);

  uint8_t count = 0;
  while (OW_SearchNext(&ow_bus, &search)) {
    count++;
    Serial.printf("Device %u | Family: 0x%02X | ROM: ", count,
                  search.rom_no[0]);
    for (int i = 0; i < 8; i++) {
      Serial.printf("%02X%s", search.rom_no[i], (i < 7) ? ":" : "");
    }
    Serial.printf(" | CRC Check: %s\n",
                  (OW_CRC8(search.rom_no, 8) == 0) ? "PASS" : "FAIL");
  }

  Serial.printf("Total 1-Wire devices enumerated: %u\n", count);
}

void loop() { delay(1000); }
