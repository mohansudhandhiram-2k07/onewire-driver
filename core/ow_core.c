#include "ow_core.h"

/* AN126 Standard Speed Timing Constants (microseconds) */
#define OW_TIME_A 6U
#define OW_TIME_B 64U
#define OW_TIME_C 60U
#define OW_TIME_D 10U
#define OW_TIME_E 9U
#define OW_TIME_F 55U
#define OW_TIME_G 0U
#define OW_TIME_H 480U
#define OW_TIME_I 70U
#define OW_TIME_J 410U

bool OW_Reset(const ow_bus_t *bus) {
  uint8_t presence;
  if (bus->irq_lock)
    bus->irq_lock(bus->ctx);
  bus->drive_low(bus->ctx);
  bus->delay_us(OW_TIME_H, bus->ctx);
  bus->release(bus->ctx);
  bus->delay_us(OW_TIME_I, bus->ctx);
  presence = (bus->read_line(bus->ctx) == 0U) ? 1U : 0U;
  if (bus->irq_unlock)
    bus->irq_unlock(bus->ctx);

  bus->delay_us(OW_TIME_J, bus->ctx);
  return (presence != 0U);
}

void OW_WriteBit(const ow_bus_t *bus, uint8_t bit) {
  if (bus->irq_lock)
    bus->irq_lock(bus->ctx);
  if (bit & 0x01U) {
    bus->drive_low(bus->ctx);
    bus->delay_us(OW_TIME_A, bus->ctx);
    bus->release(bus->ctx);
    if (bus->irq_unlock)
      bus->irq_unlock(bus->ctx);
    bus->delay_us(OW_TIME_B, bus->ctx);
  } else {
    bus->drive_low(bus->ctx);
    bus->delay_us(OW_TIME_C, bus->ctx);
    bus->release(bus->ctx);
    if (bus->irq_unlock)
      bus->irq_unlock(bus->ctx);
    bus->delay_us(OW_TIME_D, bus->ctx);
  }
}

uint8_t OW_ReadBit(const ow_bus_t *bus) {
  uint8_t bit;
  if (bus->irq_lock)
    bus->irq_lock(bus->ctx);
  bus->drive_low(bus->ctx);
  bus->delay_us(OW_TIME_A, bus->ctx);
  bus->release(bus->ctx);
  bus->delay_us(OW_TIME_E, bus->ctx);
  bit = bus->read_line(bus->ctx) & 0x01U;
  if (bus->irq_unlock)
    bus->irq_unlock(bus->ctx);

  bus->delay_us(OW_TIME_F, bus->ctx);
  return bit;
}

void OW_WriteByte(const ow_bus_t *bus, uint8_t byte) {
  for (uint8_t i = 0; i < 8U; i++) {
    OW_WriteBit(bus, byte & 0x01U);
    byte >>= 1U;
  }
}

uint8_t OW_ReadByte(const ow_bus_t *bus) {
  uint8_t byte = 0U;
  for (uint8_t i = 0; i < 8U; i++) {
    byte >>= 1U;
    if (OW_ReadBit(bus)) {
      byte |= 0x80U;
    }
  }
  return byte;
}

/* Reflected CRC-8: x^8 + x^5 + x^4 + 1 (0x8C) */
uint8_t OW_CRC8(const uint8_t *data, size_t len) {
  uint8_t crc = 0U;
  for (size_t i = 0; i < len; i++) {
    uint8_t inbyte = data[i];
    for (uint8_t bit = 0; bit < 8U; bit++) {
      uint8_t mix = (crc ^ inbyte) & 0x01U;
      crc >>= 1U;
      if (mix) {
        crc ^= 0x8CU;
      }
      inbyte >>= 1U;
    }
  }
  return crc;
}

void OW_SearchInit(ow_search_t *state) {
  for (uint8_t i = 0; i < 8U; i++) {
    state->rom_no[i] = 0U;
  }
  state->last_discrepancy = 0U;
  state->last_family_discrepancy = 0U;
  state->last_device_flag = false;
}

/* AN187 Search ROM (0xF0) Binary Tree Traversal */
bool OW_SearchNext(const ow_bus_t *bus, ow_search_t *state) {
  uint8_t id_bit_number = 1U;
  uint8_t last_zero = 0U;
  uint8_t rom_byte_number = 0U;
  uint8_t rom_byte_mask = 1U;
  bool search_result = false;

  if (!state->last_device_flag) {
    if (!OW_Reset(bus)) {
      OW_SearchInit(state);
      return false;
    }

    OW_WriteByte(bus, OW_CMD_SEARCH_ROM);

    do {
      uint8_t id_bit = OW_ReadBit(bus);
      uint8_t cmp_id_bit = OW_ReadBit(bus);
      uint8_t search_direction;

      if ((id_bit == 1U) && (cmp_id_bit == 1U)) {
        break; /* No slaves responded */
      }

      if (id_bit != cmp_id_bit) {
        search_direction = id_bit; /* All active slaves share this bit */
      } else {
        /* Discrepancy (0 and 1 present on bus) */
        if (id_bit_number < state->last_discrepancy) {
          search_direction =
              ((state->rom_no[rom_byte_number] & rom_byte_mask) > 0U) ? 1U : 0U;
        } else {
          search_direction =
              (id_bit_number == state->last_discrepancy) ? 1U : 0U;
        }

        if (search_direction == 0U) {
          last_zero = id_bit_number;
          if (last_zero < 9U) {
            state->last_family_discrepancy = last_zero;
          }
        }
      }

      if (search_direction == 1U) {
        state->rom_no[rom_byte_number] |= rom_byte_mask;
      } else {
        state->rom_no[rom_byte_number] &= (uint8_t)(~rom_byte_mask);
      }

      OW_WriteBit(bus, search_direction);

      id_bit_number++;
      rom_byte_mask <<= 1U;
      if (rom_byte_mask == 0U) {
        rom_byte_number++;
        rom_byte_mask = 1U;
      }
    } while (rom_byte_number < 8U);

    if (id_bit_number >= 65U) {
      state->last_discrepancy = last_zero;
      if (state->last_discrepancy == 0U) {
        state->last_device_flag = true;
      }
      /* CRC over all 8 ROM bytes must equal 0x00 */
      if (OW_CRC8(state->rom_no, 8U) == 0U) {
        search_result = true;
      }
    }
  }

  if (!search_result || (state->rom_no[0] == 0U)) {
    OW_SearchInit(state);
    search_result = false;
  }

  return search_result;
}
void OW_MatchROM(const ow_bus_t *bus, const uint8_t rom[8]) {
  OW_WriteByte(bus, OW_CMD_MATCH_ROM);
  for (uint8_t i = 0; i < 8U; i++) {
    OW_WriteByte(bus, rom[i]);
  }
}

void OW_SkipROM(const ow_bus_t *bus) {
  OW_WriteByte(bus, OW_CMD_SKIP_ROM); 
}