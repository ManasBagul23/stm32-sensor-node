# STM32 Environmental Sensor Node (bare-metal C)

Firmware for an **STM32F401 (Cortex-M4F)** that reads a **Bosch BME280**
temperature / pressure / humidity sensor over I2C and exposes it through an
interactive serial console with CRC-protected telemetry streaming.

Written **from scratch at register level**: no vendor HAL, no CMSIS headers, no
RTOS. The register map, startup code, linker script, drivers and the
application are all in this repository, and the hardware-independent half of
the code is covered by **53 unit tests that run on a PC**.

| | |
|---|---|
| **MCU** | STM32F401RE @ 84 MHz (NUCLEO-F401RE board) |
| **Sensor** | BME280 (or BMP280, auto-detected) on I2C1 |
| **Footprint** | ~15.8 KB flash, ~4.7 KB RAM (GCC 13.3, `-Os`) |
| **Toolchain** | `arm-none-eabi-gcc`, GNU Make, OpenOCD |
| **Tests** | Host unit tests with a mock I2C bus, ASan + UBSan in CI |

---

## Features

- **Bare-metal drivers**: clock tree (HSI → PLL 84 MHz with fallback), GPIO,
  SysTick, interrupt-driven UART, polling I2C master, independent watchdog.
- **Lock-free SPSC ring buffers** between UART interrupts and the main loop:
  no interrupt disabling on the data path.
- **I2C robustness**: per-step timeouts, the reference-manual 1/2/N-byte
  receive sequences, and **bus recovery** (9 SCL clocks + STOP) for a slave
  holding SDA low after a reset mid-transfer.
- **BME280 driver** behind an abstract `i2c_bus_t` interface (dependency
  injection), with a **non-blocking** start / poll / read API, integer-only
  compensation, BMP280 support, and **hot-plug detection**: unplug the sensor
  and it is found again automatically.
- **Cooperative time-triggered scheduler**: wrap-safe 32-bit timing, drift-free
  periods, lateness and overrun statistics per task.
- **Supervising watchdog**: the IWDG is kicked only if *every* task has run
  since the last check, not just "the main loop is alive".
- **Post-mortem crash capture**: the HardFault handler saves PC, LR, xPSR,
  CFSR/HFSR/BFAR into a `.noinit` RAM section and resets. After reboot,
  `fault` shows where it crashed and decodes the fault bits.
- **Reset-cause reporting** (power-on, brown-out, pin, software, watchdog).
- **Serial CLI**: line editing, backspace, Ctrl-C, arrow-key filtering,
  argument validation, `help`.
- **CRC-16 telemetry frames** plus a Python host tool that validates them and
  detects dropped samples.
- **Low power idle**: the core sleeps (`WFI`) between ticks.

---

## Architecture

```mermaid
flowchart TB
    subgraph APP["Application (app/)"]
        TASKS["Tasks: console · button · sensor · heartbeat · watchdog"]
        CMDS["CLI commands"]
    end
    subgraph LIB["Portable libraries (lib/, sensors/): unit-tested on host"]
        SCHED[scheduler]
        CLI[cli]
        RB[ring_buffer]
        TLM[telemetry + crc16]
        DB[debounce]
        FMT[fixed_fmt]
        BME[bme280 driver]
        BUS([i2c_bus_t interface])
    end
    subgraph DRV["Drivers (drivers/): register level"]
        UART[uart] --- I2C[i2c] --- GPIO[gpio]
        CLK[clock] --- TICK[systick] --- WDG[watchdog] --- SYS[system / fault]
    end
    subgraph PLAT["Platform (platform/)"]
        REGS["stm32f401.h register map"] --- START["startup + vector table"] --- LD["linker script"]
    end

    APP --> LIB
    APP --> DRV
    BME --> BUS
    BUS -. "target: i2c.c" .-> I2C
    BUS -. "tests: mock_i2c.c" .-> MOCK[(simulated BME280)]
    UART --> RB
    DRV --> PLAT
```

The layering rule: **nothing in `lib/` or `sensors/` includes a hardware
header.** That is what lets the same driver code run on the MCU and in the
test runner.

### Data flow

```
 BME280 --I2C--> i2c.c --i2c_bus_t--> bme280.c --> task_sensor --> telemetry_format --> uart_write
                                                                                           |
 PC terminal <--USART2 (ST-LINK VCP)-- TXE ISR <-- TX ring buffer <------------------------+
 PC terminal --USART2-- RXNE ISR --> RX ring buffer --> task_console --> cli_input --> command
```

### Sensor state machine (never blocks the loop)

```
          detect OK                   interval elapsed: start forced conversion
 ABSENT ------------> IDLE  ---------------------------------------------------> MEASURING
   ^                    ^                                                            |
   |  3 errors in a row |  conversion done: read, compensate, publish               |
   +--------------------+------------------------------------------------------------+
```

---

## Hardware

| Signal | MCU pin | NUCLEO-F401RE | BME280 breakout |
|---|---|---|---|
| I2C1 SCL | PB8 | D15 | SCL |
| I2C1 SDA | PB9 | D14 | SDA |
| 3.3 V | | 3V3 | VCC / VIN |
| GND | | GND | GND |
| Console TX/RX | PA2 / PA3 | via ST-LINK USB (virtual COM port) | |
| LED | PA5 | LD2 | |
| Button | PC13 | B1 (blue) | |

SDO to GND gives address 0x76, to VCC 0x77. Both are probed. Most breakout
boards include the 4.7 kΩ I2C pull-ups; the MCU's internal pull-ups are only a
weak fallback.

**LED**: slow 1 Hz blink = running normally; fast blink = sensor not found.
**Button**: toggles telemetry streaming.

---

## Build, test, flash

```bash
# Unit tests on your PC (only needs gcc)
make test                 # Windows/MinGW: mingw32-make test
make test SANITIZE=1      # Linux/macOS: AddressSanitizer + UBSan

# Firmware (needs arm-none-eabi-gcc on PATH)
make                      # -> build/sensor_node.elf / .bin / .hex / .map

# Flash a NUCLEO-F401RE
make flash                # OpenOCD
# or drag build/sensor_node.bin onto the NUCLEO USB drive

# Other
make check                # type-check firmware sources with host gcc
make lint                 # cppcheck
```

Toolchain downloads: [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
or [xPack](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases).
To use a toolchain that is not on `PATH`: `make CROSS=/path/to/bin/arm-none-eabi-`.

Open the console at **115200 8N1** (PuTTY, Tera Term, `screen`, `minicom`...).

---

## Console

Example session:

```text
stm32-sensor-node 1.0.0 (a1b2c3d)
reset cause: power-on
type 'help' for commands
node>
[sensor] BME280 found at 0x76
node> help
commands:
  help               list commands
  version            firmware and board information
  read               show the latest measurement
  rate [ms]          get/set the sample interval
  stream [on|off]    CRC-protected telemetry output
  stats              uptime, error counters, task stats
  i2cscan            list devices on the I2C bus
  fault [clear]      show the last crash record
  crash              trigger a HardFault (demo)
  hang               block forever (watchdog demo)
  reset              software reset
node> read
#12  T=23.47 C  P=1008.21 hPa  RH=41.302 %  (318 ms ago)
node> stream on
streaming on
$TLM,13,13002,2347,100821,41290*F762
$TLM,14,14002,2348,100822,41305*B084
```

### Telemetry frame

```
$TLM,<seq>,<uptime_ms>,<temp_centi_C>,<pressure_Pa>,<humidity_milli_%RH>*<CRC16>\r\n
```

CRC-16/CCITT-FALSE over the characters between `$` and `*`. The host tool
checks every frame and reports gaps in `seq`:

```bash
pip install pyserial
python tools/serial_monitor.py --port COM5 --csv log.csv
```

### Demonstrating the fault handling

```text
node> crash
executing an undefined instruction...

stm32-sensor-node 1.0.0 (a1b2c3d)
reset cause: software
warning: previous run crashed at pc=0x08001A2C (type 'fault')
node> fault
HardFault at pc=0x08001A2C lr=0x0800140F xpsr=0x61000000
...
  - UNDEFINSTR (undefined instruction)
tip: arm-none-eabi-addr2line -e build/sensor_node.elf <pc>
```

`hang` blocks the main loop; the watchdog resets the board about 1 s later
and the banner reports `reset cause: independent watchdog`.

---

## Design decisions

These are the choices worth discussing in a code review or interview.

**Register-level instead of HAL.** Shows the hardware details a HAL normally
hides: the RCC enable → peripheral-ready delay (errata 2.1.6), raising flash
wait states *before* raising the clock, BRR rounding, the rc_w0 error flags in
I2C SR1, the order ADDR must be cleared in, and the NVIC 4-bit priority
encoding. The struct layouts are checked against the reference manual with
`_Static_assert(offsetof(...))`.

**Lock-free ring buffer.** Single producer / single consumer with free-running
32-bit indices: `head - tail` is always the fill level even across wrap, all
slots are usable, and the power-of-two size makes indexing a mask. A compiler
barrier orders the data write before the index publish. On a single-core
Cortex-M that is sufficient; a multi-core part would need `DMB`. A unit test
forces the indices to wrap past `UINT32_MAX`.

**Critical sections only where needed.** The UART TX path enables `TXEIE` with
a read-modify-write of `CR1`, which the ISR also writes, so that one access is
guarded by saving and restoring `PRIMASK` (nestable). The I2C driver masks
interrupts for the few instructions between "clear ADDR" and "set STOP" that
the reference manual requires to run back to back.

**Wrap-safe time.** `time_reached(now, deadline)` compares
`(uint32_t)(now - deadline) < 2^31`, so nothing breaks when the millisecond
counter rolls over after 49.7 days. The scheduler tests start the clock just
before the wrap.

**Testability through dependency injection.** `bme280.c` only sees an
`i2c_bus_t` (function pointers + context). The tests plug in a simulated
device with fault injection and check initialisation order (e.g. `ctrl_hum`
must be written *before* `ctrl_meas` to take effect), error propagation,
BMP280 detection and the result of a full measurement.

**Integer-only, UB-free compensation.** Bosch's reference code left-shifts
signed values that can be negative, which is undefined behaviour in C. Those
shifts are rewritten as multiplications (same machine code with GCC).
Results are checked against the datasheet's worked example (25.08 °C,
100653 Pa) and against Bosch's floating-point formulas over a sweep of inputs
(within 1 Pa and 0.1 %RH).

**Non-blocking everything.** A conversion takes up to ~10 ms (1× oversampling)
or ~113 ms (16×). Instead of busy-waiting, the sensor task is a state machine
that starts a forced conversion, waits the datasheet's maximum time, then
polls the status register. The loop stays responsive and the CPU sleeps in
between.

**Watchdog that checks the tasks.** Kicking the watchdog from the main loop
only proves the loop is spinning. Here the watchdog task kicks only when every
other task's run counter has advanced since the last check. The IWDG is frozen
while a debugger halts the core, so breakpoints don't reset the board.

**Fault capture without a debugger.** A naked HardFault trampoline picks MSP
or PSP from `EXC_RETURN`, a C function copies the stacked frame and fault
status registers into `.noinit` RAM (magic word written last), then the board
resets. The record is discarded after a power-on reset, when RAM contents are
random.

**Reset-cause ordering.** On the STM32F4 every internal reset also asserts
the NRST pin, so `PINRSTF` is set alongside the real cause. The flags are
checked from most to least specific.

**No dynamic memory.** Everything is statically allocated; `_sbrk` is
bounded by the stack reservation in the linker script, which fails the link
if RAM is over-committed.

---

## Project layout

```
platform/   register map, Cortex-M intrinsics, startup code, linker script, syscalls
bsp/        board pin map (the only file to change for another board)
drivers/    clock, gpio, systick, uart, i2c, watchdog, system (reset cause / faults)
lib/        ring_buffer, scheduler, cli, crc16, telemetry, debounce, fixed_fmt
sensors/    bme280 driver
app/        main, tasks, CLI commands
tests/      unit tests, test framework, mock I2C device
tools/      serial_monitor.py
.github/    CI: unit tests with sanitizers, firmware build, cppcheck
```

## Ideas for extension

- UART TX via DMA, I2C via interrupts or DMA
- Port the task layer to FreeRTOS (tasks + queues) and compare
- STOP-mode low power between samples, woken by the RTC
- Store configuration in flash with CRC and wear levelling
- Bootloader with firmware update over UART (signed image + A/B slots)
- Hardware-in-the-loop test with a second board acting as the I2C slave
