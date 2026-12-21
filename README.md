# Portable 1-Wire Protocol Driver (C11)

A layered, zero-HAL 1-Wire master driver built from Maxim AN126 / AN187 specifications, validated across **Wokwi ESP32** simulation and **STM32F446RE** hardware using both `TIM6` bit-banging and `USART1` single-wire half-duplex (`CR3_HDSEL`) backends.

**Live Simulation:** [Run the 3-sensor DS18B20 project on Wokwi](https://wokwi.com/projects/483003603719455745)

## Architecture

```text
onewire-driver/
├── core/
│   ├── ow_core.h / ow_core.c       # AN126 timing, CRC-8 (0x8C), Search ROM (0xF0), Match/Skip ROM
│   └── ds18b20.h / ds18b20.c       # DS18B20 commands (0x44 / 0xBE), fixed-point milli-Celsius math
├── ports/
│   ├── wokwi-esp32/                # v0.1 / v0.2: 3-sensor multi-drop simulation
│   └── stm32f446re/
│       ├── ow_port_stm32.h / .c    # v0.3: PA8 open-drain + TIM6 (1 µs) + PA9 DSO strobe
│       └── ow_port_usart.h / .c    # v0.4: USART1 (PA9) half-duplex (9600 / 115200 baud)
└── media/
    └── stm32_usart1.png            # Serial Monitor capture from Nucleo-F446RE
```

`core/ow_core.c` and `core/ds18b20.c` contain zero platform-specific headers or floating-point math. Porting to a new MCU only requires implementing the `ow_bus_t` callbacks (`drive_low`, `release`, `read_line`, `delay_us`, `irq_lock`, `irq_unlock`).

## Milestones

| Tag | Platform | Key Implementation | Verification |
| :--- | :--- | :--- | :--- |
| `v0.1-wokwi-search-rom` | Wokwi ESP32 | Multi-drop `Search ROM (0xF0)` tree enumeration | 3 DS18B20 sensors enumerated, CRC-8 PASS |
| `v0.2-ds18b20-driver` | Wokwi ESP32 | Parallel `Convert T (0x44)` + `Match ROM (0x55)` reads | Distinct live temperatures, scratchpad CRC-8 OK |
| `v0.3-stm32-bitbang` | NUCLEO-F446RE | 180 MHz SYSCLK, `PA8` open-drain, `TIM6` 1 µs tick, `PA9` strobe | Live hardware DS18B20 reads (28.437 °C – 34.125 °C) |
| `v0.4-stm32-usart` | NUCLEO-F446RE | `USART1` (`PA9`) `CR3_HDSEL` open-drain, zero IRQ masking | Live hardware DS18B20 reads (27.625 °C – 33.437 °C, `[CRC OK]`) |

## Backend Comparison: `TIM6` Bit-Bang vs. `USART1` Half-Duplex

| Metric | `v0.3` — `TIM6` Bit-Bang (`PA8`) | `v0.4` — `USART1` Half-Duplex (`PA9`) |
| :--- | :--- | :--- |
| **Hardware Used** | Open-Drain GPIO (`PA8`) + `TIM6` (1 µs) + DSO Strobe (`PA9`) | `USART1` (`PA9`, AF7, Open-Drain) with `CR3_HDSEL` |
| **Timing Source** | Software busy-wait polling `TIM6->CNT` | Hardware baud generator (`9600` / `115200` on 90 MHz APB2) |
| **Interrupt Locking** | Requires `cpsid i` / `cpsie i` (`PRIMASK`) inside bit slots | None — shift register handles sub-bit timing |
| **Reset / Presence** | `480 µs` low, `70 µs` wait, `IDR` read | `0xF0` TX at `9600` baud; `rx != 0xF0` = Presence |
| **Read / Write Slots** | Manual GPIO toggling | `0xFF` (Write-1 / Read) and `0x00` (Write-0) at `115200` baud |

## STM32F446RE Wiring

| Backend | Signal | Nucleo Pin | Pull-Up | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Bit-Bang (`v0.3`)** | `DQ` | `PA8` (`D7`) | 4.7 kΩ to `3V3` | External power (`3V3` / `GND`) |
| **Bit-Bang (`v0.3`)** | `DSO Strobe` | `PA9` (`D8`) | None (Push-Pull) | Pulses HIGH around `GPIOA->IDR` read |
| **USART (`v0.4`)** | `DQ` | `PA9` (`D8`) | 4.7 kΩ to `3V3` | `AF7`, `OTYPER=1`, `USART_CR3_HDSEL` |
| **Console** | `USART2` | `PA2` / `PA3` | — | ST-LINK VCP at `115200 8N1` |

## Hardware Verification

<p align="center">
  <img src="media/One_Wire_UART.jpeg" alt="Hardware" width="15%" height="50%">
  &nbsp;
  <img src="media/stm32_usart1.png" alt="USART1 Half-Duplex Output" width="48%" height="50%">
  <br>
  <em>Nucleo-F446RE USART1 half-duplex pinch test: 27.625 °C → 33.437 °C → 33.250 °C (all [CRC OK]).</em>
</p>

## Building & Running

- **Wokwi Simulation:** Open the [live Wokwi project](https://wokwi.com/projects/483003603719455745) or load `ports/wokwi-esp32/` with `core/` files.
- **STM32F446RE:** Import `core/` and `ports/stm32f446re/` into STM32CubeIDE (`NUCLEO-F446RE`, Empty C Project) and flash via on-board ST-LINK.
