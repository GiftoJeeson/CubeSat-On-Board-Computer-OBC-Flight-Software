<p align="center">
  <img src="docs/banner.jpg" alt="CubeSat OBC Flight Software Banner" width="100%">
</p>

<p align="center">
  <img src="https://shields.io" alt="STM32F407">
  <img src="https://shields.io" alt="FreeRTOS">
  <img src="https://shields.io" alt="Renode">
  <img src="https://shields.io" alt="C99">
</p>

# CubeSat On-Board Computer (OBC) Flight Software

![CI](https://github.com/GiftoJeeson/cubesat-obc/actions/workflows/ci.yml/badge.svg)

Flight-software prototype for a CubeSat on-board computer (OBC): portable C flight logic with requirements-driven unit tests, a Python space-environment simulator, a CRC-protected telemetry link, and a FreeRTOS port that runs on an **emulated** STM32F407 in Renode.

> **Status: work in progress, no hardware.** Everything runs on a PC or in an emulator. Physical values are illustrative assumptions, and the firmware has not been run on a physical board. See [Limitations](#limitations).

## Highlights

- **Mode state machine in C** (BOOT, DETUMBLE, NOMINAL, LOW_POWER, SAFE) with battery hysteresis and automatic recovery from SAFE after 60 s of continuous valid sensor data.
- **Requirements first:** eight written requirements (OBC-01 to OBC-08), each covered by unit tests that include exact-threshold cases. GitHub Actions builds on Linux with warnings treated as errors and runs all tests on every push.
- **Telemetry packets** with CRC-16/CCITT-FALSE. The C encoder and decoder are cross-checked by an independently written Python decoder.
- **Closed-loop simulation:** a Python model of orbit, eclipse, solar power, battery and spin drives the C firmware and reacts to its mode decisions.
- **FreeRTOS on an emulated STM32F407** (STM32F4 Discovery model in Renode) running the same mode and packet code, with interactive commands over USART2.

## Demo: firmware running in Renode

<img src="docs/renode_uart.png" alt="UART output of the CubeSat OBC firmware running under FreeRTOS in Renode" width="720">

*UART output of the STM32 firmware in Renode: mode transitions, telemetry packets in hex, and keyboard commands.*

**Keyboard commands** (click inside the `sysbus.usart2` window and press a key; the mode task reacts within about one second):

| Key | Effect on the simulated inputs | Mode result |
|-----|--------------------------------|-------------|
| `d` | Spin rate set to 3.5 deg/s | None while in NOMINAL (no rule re-enters DETUMBLE, see [open questions](docs/open-questions.md)). Takes effect when leaving BOOT or SAFE. |
| `n` | Battery 85 %, spin 0.2 deg/s | DETUMBLE to NOMINAL, or LOW_POWER to NOMINAL |
| `l` | Battery 20 % | NOMINAL to LOW_POWER |
| `s` | Sensor data age set to 6000 ms (above the 5000 ms limit) and the valid-data streak reset | Any mode except BOOT goes to SAFE |
| `r` | Sensor data age 100 ms and the valid-data streak set to 60 s (a shortcut that skips the 60 s wait) | SAFE recovery per OBC-06 |

**Reading a telemetry line.** For `A5 05 01 01 03 52 01 5E ...`:

| Bytes | Field | Value |
|-------|-------|-------|
| `A5` | Sync byte | start of packet |
| `05` | Payload length | 5 bytes |
| `01` | Packet ID | housekeeping |
| `01` | Mode | DETUMBLE |
| `03 52` | Battery | 850 steps of 0.1 % = 85.0 % |
| `01 5E` | Spin rate | 350 steps of 0.01 deg/s = 3.50 deg/s |
| (last two bytes) | CRC-16 | checked by the receiver |

## Architecture

```mermaid
flowchart LR
    subgraph CORE["core/ (portable C, unit-tested)"]
        MODE["mode.c<br/>state machine"]
        PKT["packet.c<br/>telemetry + CRC-16"]
    end
    subgraph PC["PC build"]
        SIM["Python simulator<br/>orbit, eclipse, battery, spin"]
        HOST["obc_host<br/>wrapper program"]
        GS["Python ground station<br/>independent decoder"]
    end
    subgraph MCU["STM32F407 build (FreeRTOS, Renode)"]
        TASKS["FreeRTOS tasks"]
        UART["USART2<br/>telemetry and commands"]
    end
    SIM <--> HOST
    HOST --> MODE
    HOST --> PKT
    PKT --> GS
    TASKS --> MODE
    TASKS --> PKT
    TASKS <--> UART
```

The code in `core/` contains no hardware-specific calls. The same sources are compiled for the PC build (tests and simulator) and for the STM32 build. The STM32 project holds copies of the four `core/` files, which are kept byte-identical and checked with `git diff --no-index`.

### STM32 firmware structure

Three FreeRTOS tasks, created with `xTaskCreate` in `Core/Src/freertos.c`:

| Task | Priority | Stack | Period | Job |
|------|----------|-------|--------|-----|
| `cmd` | idle + 4 | 256 words | about 60 ms (10 ms UART poll, then 50 ms delay) | Reads single-key commands from USART2 and sends them to a queue |
| `mode` | idle + 3 | 512 words | 1 s | Applies queued commands to the simulated inputs, calls `mode_next()`, logs mode transitions |
| `tlm` | idle + 2 | 512 words | 1.5 s | Encodes a housekeeping packet, decodes it again as a self-check, prints it in hex |

- A **queue** (8 bytes) carries commands from `cmd` to `mode`.
- A **mutex** serialises all UART output, so lines from different tasks are not interleaved.
- Battery, spin, sensor age and the current mode are shared through `volatile` globals. They are **not** lock-protected yet (see Limitations).
- Inputs are **simulated by keyboard commands**. The STM32 build is not yet driven by the orbit simulator.

## Requirements and verification

- Requirements: [docs/requirements.md](docs/requirements.md) (OBC-01 to OBC-08).
- Known design gaps: [docs/open-questions.md](docs/open-questions.md).
- Tests: `tests/test_mode.c` and `tests/test_packet.c`, plus a cross-language link test (`sim/link_test.py`) that decodes packets from the C firmware with an independent Python implementation.
- New behaviour starts as a requirement and a failing test, then the code.

## Results

### Orbit, eclipse and battery

![Battery over six orbits](docs/soc_plot.png)

With the assumed values, the orbit period is 94.5 min, with 35.7 min of eclipse per orbit.

### Closed loop with the C firmware

![Closed loop](docs/closed_loop.png)

With a 6 W NOMINAL load, the satellite cannot sustain NOMINAL mode. The battery falls to 30 %, the firmware switches to LOW_POWER (2 W), the battery recovers to 40 %, and the cycle repeats: 14 mode changes over 8 orbits. Hysteresis prevents rapid flipping. The result also shows that this NOMINAL load is too high for the assumed power budget.

### Tumble and sensor-dropout scenario

![Tumble and dropout scenario](docs/scenario_tumble.png)

The satellite starts spinning at 8 deg/s, enters DETUMBLE, and returns to NOMINAL once the spin is below 0.5 deg/s. A 2-minute sensor dropout at minute 300 sends it to SAFE. The first version of this scenario showed that SAFE had no exit, which led to requirement OBC-06 (recovery after 60 s of continuous valid data). The satellite now returns to NOMINAL at about minute 302.8.

## Build and run

### PC build (Windows, PowerShell)

Requirements: GCC, Python 3.10 or newer, Git.

```
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install numpy matplotlib

.\scripts\test.ps1

gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -Icore core/mode.c core/packet.c sim/obc_host.c -o sim/obc_host.exe
python sim/closed_loop.py
python sim/scenario_tumble.py
python sim/link_test.py
```

### STM32 build (emulated)

Requirements: STM32CubeIDE 1.19.0 and [Renode](https://renode.io) (tested with 1.17.1).

1. In STM32CubeIDE: **File, Import, Existing Projects into Workspace**, select `stm32/cubesat_obc` (untick "Copy projects into workspace").
2. Build the **Debug** configuration. This creates `Debug/cubesat_obc.elf`, which is not stored in the repository.
3. Start Renode and run the script:

```
include @C:/dev/cubesat-obc/stm32/renode/cubesat_obc.resc
```

   Use the path where you cloned the repository. To use an ELF from another location, set `$bin` before running the script, for example `$bin=@C:/path/to/cubesat_obc.elf`.
4. Click inside the `sysbus.usart2` window and type the commands from the table above.

Regenerating code in the CubeMX configuration (`cubesat_obc.ioc`) needs the STM32Cube MCU package for F4, version 1.28.3.

## Design decisions

- **Test first.** Requirement, failing test, then code.
- **Hysteresis** on the battery thresholds, so a battery near a limit does not cause constant mode changes.
- **Confirmation time before leaving SAFE,** so a single good reading does not end a fault state.
- **Untrusted input.** The packet decoder checks sync byte, length, CRC and content before reading any payload, so it never reads outside its buffer.
- **Independent cross-check.** A mistake shared by an encoder and its own decoder would pass round-trip tests, so the format is also decoded by a separately written Python implementation.
- **Portable core.** Flight logic has no hardware calls, which is why the same code runs in unit tests, in the simulator, and on the emulated microcontroller.

## Limitations

- All physical values (orbit, solar power, loads, battery size, thresholds) are illustrative, not from a real mission.
- Simulator: circular orbit, Sun in the orbit plane, simple cylindrical Earth shadow, constant solar power in sunlight, simple battery model, perfect sensors with no noise.
- The spin decay in DETUMBLE is a placeholder, not a magnetic (B-dot) control model.
- The simulation step (10 s) is coarser than the 5 s sensor timeout, so that timeout cannot be tested precisely there.
- The STM32 firmware runs only in **emulation** (Renode). Renode models part of the chip, and it logs warnings for registers it does not implement. It has not been tested on a physical board.
- In the STM32 build, the mode inputs (battery, spin, sensor age) come from keyboard commands, not from the orbit simulator, and the sensor age does not grow over time.
- STM32 firmware design limits: UART receive is polled (a 10 ms HAL poll inside the highest-priority task), not interrupt-driven, so fast typing can lose characters. The shared state is kept in `volatile` globals without a lock, so the telemetry task can read values from different moments. The mode task assumes an exact 1 s period (it uses `vTaskDelay`, not `vTaskDelayUntil`). Stack overflow checking and stack high-water monitoring are not enabled yet. Return values of task and queue creation are not checked.
- No rule moves the satellite from NOMINAL back to DETUMBLE if its spin increases.
- The STM32 project is not built in CI.
- Only a single damaged packet is tested on the telemetry link.

## Roadmap

- B-dot detumbling controller and a physical spin model
- Drive the emulated STM32 firmware from the Python simulator over a Renode UART socket
- Ground-command recovery from SAFE
- Fault injection (noisy sensors, corrupted telemetry in the loop)
- Build the STM32 project in CI
- Interrupt-driven UART receive, a consistent snapshot of shared state (mutex or queue), `vTaskDelayUntil`, stack-overflow checking
- A requirement and test for re-entering DETUMBLE when spin increases

## Repository layout

| Folder | Contents |
|--------|----------|
| `core/` | Portable C: mode state machine, telemetry packets and CRC |
| `tests/` | C unit tests |
| `sim/` | Python simulator, firmware wrapper, ground-station decoder, link test |
| `stm32/cubesat_obc/` | STM32CubeIDE project: FreeRTOS firmware for STM32F407 |
| `stm32/renode/` | Renode script to run the firmware in emulation |
| `docs/` | Requirements, open questions and result images |
| `scripts/` | Test script |

## Third-party code

`stm32/cubesat_obc/Drivers` and `stm32/cubesat_obc/Middlewares` contain the STM32 HAL, CMSIS and the FreeRTOS kernel, each under its own license (the license files are kept in those folders).

## Author

Gifto Jeeson, Electrical and Electronics Engineering student, Karunya Institute of Technology and Sciences. [LinkedIn](https://www.linkedin.com/in/giftojeeson/)
