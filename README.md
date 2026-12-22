# Portable 1-Wire Protocol Driver (C11)

A layered, zero-HAL 1-Wire master driver built from Maxim **AN126 / AN187** specifications, validated across **Wokwi ESP32** simulation and **STM32F446RE** hardware using both `TIM6` bit-banging and `USART1` single-wire half-duplex (`CR3_HDSEL`) backends.

**Live Simulation:** [Run the 3-sensor DS18B20 project on Wokwi](https://wokwi.com/projects/483003603719455745)

---

## Architecture

```text
onewire-driver/
├── core/
│   ├── ds18b20.c / ds18b20.h       # DS18B20 commands (0x44 / 0xBE), fixed-point milli-Celsius math
│   └── ow_core.c / ow_core.h       # AN126 timing, CRC-8 (0x8C), Search ROM (0xF0), Match/Skip ROM
├── docs/
├── media/
│   ├── 01_bench_rig.jpeg           # Full bench rig: Nucleo-F446RE, DS18B20, Siglent DSO & Serial Monitor
│   ├── 02_full_transaction.jpeg    # Full Reset + Presence + 0xCC Skip ROM transaction
│   ├── 03_write0_slot.jpeg         # Zoomed Write-0 slot (-Wid = 77.70 µs, ΔT = 78.20 µs)
│   ├── 04_write1_slot.jpeg         # Zoomed Write-1 slot (-Wid = 8.90 µs, ΔT = 93.60 µs)
│   ├── 05_rise_time.jpeg           # 4.7 kΩ pull-up RC rise time zoom (1.52 µs)
│   ├── One_Wire_UART.jpeg          # Hardware wiring closeup
│   └── stm32_usart1.png            # Serial Monitor pinch test capture
└── ports/
    ├── stm32f446re/
    │   ├── main.c
    │   ├── ow_port_stm32.c / .h    # v0.3: PA8 open-drain + TIM6 (1 µs) + PA9 DSO strobe
    │   └── ow_port_usart.c / .h    # v0.4: USART1 (PA9) half-duplex (9600 / 115200 baud)
    └── wokwi-esp32/
        ├── diagram.json
        ├── ow_core.c -> ../../core/ow_core.c
        ├── ow_core.h -> ../../core/ow_core.h
        ├── sketch.ino
        └── wokwi.toml
```

`core/ow_core.c` and `core/ds18b20.c` contain zero platform-specific headers or floating-point math. Porting to a new MCU only requires implementing the `ow_bus_t` callbacks (`drive_low`, `release`, `read_line`, `delay_us`, `irq_lock`, `irq_unlock`).

---

## Milestones

| Tag | Platform | Key Implementation | Verification |
| :--- | :--- | :--- | :--- |
| `v0.1-wokwi-search-rom` | Wokwi ESP32 | Multi-drop `Search ROM (0xF0)` tree enumeration | 3 DS18B20 sensors enumerated, CRC-8 PASS |
| `v0.2-ds18b20-driver` | Wokwi ESP32 | Parallel `Convert T (0x44)` + `Match ROM (0x55)` reads | Distinct live temperatures, scratchpad CRC-8 OK |
| `v0.3-stm32-bitbang` | NUCLEO-F446RE | 180 MHz SYSCLK, `PA8` open-drain, `TIM6` 1 µs tick, `PA9` strobe | Live hardware DS18B20 reads (28.437 °C – 34.125 °C) |
| `v0.4-stm32-usart` | NUCLEO-F446RE | `USART1` (`PA9`) `CR3_HDSEL` open-drain, zero IRQ masking | Live hardware DS18B20 reads (27.625 °C – 33.437 °C, `[CRC OK]`) |

---

## Backend Comparison: `TIM6` Bit-Bang vs. `USART1` Half-Duplex

| Metric | `v0.3` — `TIM6` Bit-Bang (`PA8`) | `v0.4` — `USART1` Half-Duplex (`PA9`) |
| :--- | :--- | :--- |
| **Hardware Used** | Open-Drain GPIO (`PA8`) + `TIM6` (1 µs) + DSO Strobe (`PA9`) | `USART1` (`PA9`, AF7, Open-Drain) with `CR3_HDSEL` |
| **Timing Source** | Software busy-wait polling `TIM6->CNT` | Hardware baud generator (`9600` / `115200` on 90 MHz APB2) |
| **Interrupt Locking** | Requires `cpsid i` / `cpsie i` (`PRIMASK`) inside bit slots | None — shift register handles sub-bit timing |
| **Reset / Presence** | `480 µs` low, `70 µs` wait, `IDR` read | `0xF0` TX at `9600` baud; `rx != 0xF0` = Presence |
| **Read / Write Slots** | Manual GPIO toggling | `0xFF` (Write-1 / Read) and `0x00` (Write-0) at `115200` baud |

---

## STM32F446RE Wiring

| Backend | Signal | Nucleo Pin | Pull-Up | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Bit-Bang (`v0.3`)** | `DQ` | `PA8` (`D7`) | 4.7 kΩ to `3V3` | External power (`3V3` / `GND`) |
| **Bit-Bang (`v0.3`)** | `DSO Strobe` | `PA9` (`D8`) | None (Push-Pull) | Pulses HIGH around `GPIOA->IDR` read |
| **USART (`v0.4`)** | `DQ` | `PA9` (`D8`) | 4.7 kΩ to `3V3` | `AF7`, `OTYPER=1`, `USART_CR3_HDSEL` |
| **Console** | `USART2` | `PA2` / `PA3` | — | ST-LINK VCP at `115200 8N1` |

---

## Hardware & DSO Verification (`v0.4` — `USART1` Half-Duplex on `PA9`)

Captured on a **Siglent SDS 1102CML+** (10× probe, DC coupling, `1.00 V/div`, falling-edge trigger at `1.60 V`) probing `PA9` (`D8`) with a `4.7 kΩ` external pull-up to `3V3` and a live DS18B20 sensor.

<p align="center">
  <img src="media/01_bench_rig.jpeg" alt="STM32F446RE DS18B20 and Siglent SDS 1102CML+ Lab Bench Rig" width="760">
  <br>
  <em>Live test rig: Nucleo-F446RE, DS18B20 probe, 4.7 kΩ pull-up, Siglent SDS 1102CML+ capturing the full transaction, and serial output showing 27.562 °C [CRC OK].</em>
</p>

### Timing Verification Table

$$\text{Error (\%)} = \frac{|T_{\text{measured}} - T_{\text{theoretical}}|}{T_{\text{theoretical}}} \times 100$$

| Parameter | DS18B20 Spec | Theoretical (`USART1` @ `APB2 = 90 MHz`) | DSO Measured | Error vs. Theory | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`tRSTL`** (Reset LOW, `0xF0` @ `9600` baud) | ≥ 480 µs | 520.8 µs (5 × 104.17 µs) | **514.0 µs** (`-Wid`) | 1.31% | PASS |
| **`tPDHIGH`** (Release before Presence) | 15–60 µs | Slave-controlled | **33.40 µs** (`+Wid`) | — | PASS |
| **`tPDLOW`** (Presence LOW) | 60–240 µs | Slave-controlled | **98.00 µs** / **121.6 µs** | — | PASS |
| **`tLOW0`** (Write-0, `0x00` @ `115200` baud) | 60–120 µs | 78.13 µs (9 × 8.68 µs) | **77.70 µs** (`-Wid`) / **78.20 µs** (`ΔT`) | 0.54% / 0.10% | PASS |
| **`tLOW1`** (Write-1 / Read, `0xFF` @ `115200` baud) | 1–15 µs | 8.68 µs (1 × 8.68 µs) | **8.90 µs** (`-Wid`) | 2.53% | PASS |
| **Slot Period** (consecutive Write-1) | ≥ 60 µs | 86.81 µs (10-bit frame) | **93.60 µs** (`ΔT`, 10.68 kHz) | — | PASS |
| **Rise Time** (10% → 90%, `4.7 kΩ` pull-up) | — | RC-limited | **1.52 µs** (`M 1.00 µs/div`) | — | PASS |

### Captured Oscilloscope Waveforms

<p align="center">
  <img src="media/02_full_transaction.jpeg" alt="Full 1-Wire Reset, Presence, and 0xCC Transaction" width="48%">
  &nbsp;
  <img src="media/03_write0_slot.jpeg" alt="Write-0 Slot Zoom (77.70 us)" width="48%">
</p>
<p align="center">
  <img src="media/04_write1_slot.jpeg" alt="Write-1 Slot Zoom (8.90 us)" width="48%">
  &nbsp;
  <img src="media/05_rise_time.jpeg" alt="4.7k Pull-Up RC Rise Time (1.52 us)" width="48%">
</p>

### Serial Monitor & Wiring Verification

<p align="center">
  <img src="media/One_Wire_UART.jpeg" alt="Hardware Wiring" width="22%">
  &nbsp;
  <img src="media/stm32_usart1.png" alt="USART1 Half-Duplex Output" width="52%">
  <br>
  <em>Nucleo-F446RE USART1 half-duplex pinch test: 27.625 °C → 33.437 °C → 33.250 °C (all [CRC OK]).</em>
</p>

---

## Building & Running

- **Wokwi Simulation:** Open the [live Wokwi project](https://wokwi.com/projects/483003603719455745) or load `ports/wokwi-esp32/` with `core/` files.
- **STM32F446RE:** Import `core/` and `ports/stm32f446re/` into STM32CubeIDE (`NUCLEO-F446RE`, Empty C Project) and flash via on-board ST-LINK.
