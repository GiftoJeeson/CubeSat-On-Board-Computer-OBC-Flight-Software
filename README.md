# CubeSat OBC

![CI](https://github.com/GiftoJeeson/cubesat-obc/actions/workflows/ci.yml/badge.svg)

Firmware and a space-environment simulator for a CubeSat on-board computer (OBC). The flight logic is written in portable C, checked by automated unit tests, and exercised in a closed loop against a Python simulator of orbit, eclipse, battery and spin.

**Status: work in progress.** This is a learning project built without hardware. It is not flight-qualified, and every physical value is an illustrative assumption (see [Limitations](#limitations)).

## What it does

- Mode state machine in C: BOOT, DETUMBLE, NOMINAL, LOW_POWER, SAFE (`core/mode.c`)
- Battery protection with hysteresis: enter LOW_POWER below 30 %, leave above 40 %
- Automatic recovery from SAFE after 60 s of continuous valid sensor data
- Telemetry packets with CRC-16/CCITT-FALSE: encoder and decoder in C (`core/packet.c`)
- Python simulator: circular orbit, eclipse, solar power, battery and spin
- An independent Python ground-station decoder that cross-checks the packets produced by the C code

## Architecture

```mermaid
flowchart LR
    SIM["Python simulator<br/>orbit, eclipse, battery, spin"] -- "battery, spin, sensor timing" --> FW["C firmware core<br/>mode state machine"]
    FW -- "mode" --> SIM
    FW --> PKT["Telemetry encoder<br/>packet + CRC-16"]
    PKT -- "packet bytes" --> GS["Python ground station<br/>independent decoder"]
```

The code in `core/` contains no hardware-specific calls. The same logic is tested on a PC today and is designed to be reused on a microcontroller later.

## Requirements and tests

- Requirements are written in [docs/requirements.md](docs/requirements.md) (OBC-01 to OBC-08). Each one has unit tests, including tests exactly at the threshold values.

- Known design gaps are tracked in [docs/open-questions.md](docs/open-questions.md).
- GitHub Actions builds the code on Linux with warnings treated as errors, runs the unit tests, and runs a cross-language telemetry test on every push.

## Results

### Orbit, eclipse and battery

![Battery over six orbits](docs/soc_plot.png)

With the assumed values, the orbit period is 94.5 min, with 35.7 min of eclipse per orbit.

### Closed loop with the C firmware

![Closed loop](docs/closed_loop.png)

With a 6 W NOMINAL load, the satellite cannot sustain NOMINAL mode. The battery falls to 30 %, the firmware switches to LOW_POWER (2 W), the battery recovers to 40 %, and the cycle repeats: 14 mode changes over 8 orbits. The hysteresis prevents rapid flipping. The result also shows that the NOMINAL load is too high for this power budget.

### Tumble and sensor-dropout scenario

![Tumble and dropout scenario](docs/scenario_tumble.png)

The satellite starts spinning at 8 deg/s, enters DETUMBLE, and returns to NOMINAL once the spin is below 0.5 deg/s. A 2-minute sensor dropout at minute 300 sends it to SAFE. The first version of this scenario showed that SAFE had no exit, which led to requirement OBC-06 (recovery after 60 s of continuous valid data). The satellite now returns to NOMINAL at about minute 302.8.

## Build and run (Windows, PowerShell)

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

## Repository layout

| Folder | Contents |
|--------|----------|
| `core/` | Portable C: mode state machine, telemetry packets and CRC |
| `tests/` | C unit tests |
| `sim/` | Python simulator, firmware wrapper, ground-station decoder, link test |
| `docs/` | Requirements, open questions and result plots |
| `scripts/` | Test script |

## Design decisions

- **Test first.** New behaviour starts as a requirement and a failing test, then the code.
- **Hysteresis** on the battery thresholds, so a battery near a limit does not cause constant mode changes.
- **Untrusted input.** The packet decoder checks the sync byte, length, CRC and content before reading any payload, so it never reads outside its buffer.
- **Independent cross-check.** The CRC and packet format are also decoded by a separately written Python implementation, because a mistake shared by an encoder and its own decoder would not be caught by round-trip tests.

## Limitations

- All physical values (orbit, solar power, loads, battery size, thresholds) are illustrative, not from a real mission.
- Circular orbit, Sun in the orbit plane, simple cylindrical Earth shadow, constant solar power in sunlight, simple battery model.
- The spin decay in DETUMBLE is a placeholder, not a magnetic (B-dot) control model.
- The simulation step (10 s) is coarser than the 5 s sensor timeout, so that timeout cannot be tested precisely in simulation.
- Sensor data is perfect (no noise), and the only link error tested is one damaged packet.

- Not yet run on a microcontroller or an RTOS. No hardware has been built.

## Roadmap

- B-dot detumbling controller and a physical spin model
- Port to an STM32 microcontroller with FreeRTOS
- Ground-command recovery from SAFE
- More fault injection (noisy sensors, corrupted telemetry in the loop)