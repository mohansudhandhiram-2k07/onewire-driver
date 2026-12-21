#ifndef OW_CORE_H
#define OW_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// 1-Wire ROM Commands 

#define OW_CMD_SEARCH_ROM 0xF0U
#define OW_CMD_READ_ROM 0x33U
#define OW_CMD_MATCH_ROM 0x55U
#define OW_CMD_SKIP_ROM 0xCCU


typedef struct {
  void (*drive_low)(void *ctx);
  void (*release)(void *ctx);
  uint8_t (*read_line)(void *ctx);
  void (*delay_us)(uint32_t us, void *ctx);
  void (*irq_lock)(void *ctx);                  // To disable INTERR
  void (*irq_unlock)(void *ctx);                // To enable INTERR
  void *ctx;
} ow_bus_t;

// Search algo helpers

typedef struct {
  uint8_t rom_no[8];
  uint8_t last_discrepancy;
  uint8_t last_family_discrepancy;
  bool last_device_flag;
} ow_search_t;

bool OW_Reset(const ow_bus_t *bus);
void OW_WriteBit(const ow_bus_t *bus, uint8_t bit);
uint8_t OW_ReadBit(const ow_bus_t *bus);
void OW_WriteByte(const ow_bus_t *bus, uint8_t byte);
uint8_t OW_ReadByte(const ow_bus_t *bus);
uint8_t OW_CRC8(const uint8_t *data, size_t len);

void OW_SearchInit(ow_search_t *state);
bool OW_SearchNext(const ow_bus_t *bus, ow_search_t *state);
void OW_MatchROM(const ow_bus_t *bus, const uint8_t rom[8]);
void OW_SkipROM(const ow_bus_t *bus);

#ifdef __cplusplus
}
#endif

#endif 