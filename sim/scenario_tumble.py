import subprocess
import numpy as np
import matplotlib.pyplot as plt

# ---- Assumptions (illustrative values, not from a real mission) ----
MU_EARTH = 3.986004418e14   # Earth's gravity constant, m^3/s^2
R_EARTH = 6371e3            # Earth radius, m
ALTITUDE = 500e3            # orbit height above ground, m

SOLAR_W = 7.0               # solar power in sunlight, W
BATTERY_WH = 20.0           # battery capacity, watt-hours
CHARGE_EFF = 0.9            # fraction of surplus power that is stored
START_SOC = 80.0            # starting battery level, percent

# Power use per mode, in watts (NOMINAL is lower than in Step 12 so the battery stays healthy)
LOAD_BY_MODE = {
    "BOOT": 3.0,
    "DETUMBLE": 4.0,
    "NOMINAL": 3.0,
    "LOW_POWER": 2.0,
    "SAFE": 1.5,
}
MODE_LEVEL = {"BOOT": 0, "DETUMBLE": 1, "NOMINAL": 2, "LOW_POWER": 3, "SAFE": 4}

START_RATE_DPS = 8.0        # spin rate after release from the launcher, deg/s
TAU_MIN = 20.0              # PLACEHOLDER: spin decays with this time constant while detumbling
DROPOUT_START_MIN = 300.0   # sensor data is lost from this time...
DROPOUT_LENGTH_MIN = 2.0    # ...for this many minutes

DT = 10.0                   # time step, seconds
ORBITS = 6                  # number of orbits to simulate
FIRMWARE = "sim/obc_host.exe"


# ---- Orbit ----
a = R_EARTH + ALTITUDE
period = 2 * np.pi * np.sqrt(a**3 / MU_EARTH)


def in_eclipse(theta):
    behind_earth = np.cos(theta) < 0
    inside_shadow = abs(a * np.sin(theta)) < R_EARTH
    return bool(behind_earth and inside_shadow)


# ---- Start the C firmware ----
try:
    firmware = subprocess.Popen(
        [FIRMWARE],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        text=True,
    )
except FileNotFoundError:
    raise SystemExit("Firmware program not found. Compile it first.")


def ask_firmware(soc, rate_dps, ms_since_valid, ms_valid_streak=0):
    firmware.stdin.write(f"{soc:.3f} {rate_dps:.3f} {ms_since_valid} {ms_valid_streak}\n")
    firmware.stdin.flush()
    return firmware.stdout.readline().split()[0]


# ---- Simulation ----
times_min = []

soc_list = []
rate_list = []
mode_list = []
changes = []

soc = START_SOC
rate = START_RATE_DPS
mode = "BOOT"
ms_since_valid = 0
valid_streak = 0
t = 0.0
while t <= ORBITS * period:
    minute = t / 60.0
    theta = 2 * np.pi * t / period
    eclipse = in_eclipse(theta)

    # Physics: battery
    generated = 0.0 if eclipse else SOLAR_W
    net = generated - LOAD_BY_MODE[mode]
    if net > 0:
        net = net * CHARGE_EFF
    soc = soc + 100.0 * net * (DT / 3600.0) / BATTERY_WH
    soc = min(max(soc, 0.0), 100.0)

    # Physics: the spin slows down only while the firmware is in DETUMBLE
    if mode == "DETUMBLE":
        rate = rate * np.exp(-(DT / 60.0) / TAU_MIN)

    # Fault: during the dropout window, "time since valid data" keeps growing
    dropout = DROPOUT_START_MIN <= minute < DROPOUT_START_MIN + DROPOUT_LENGTH_MIN
    if dropout:
        ms_since_valid = ms_since_valid + int(DT * 1000)
        valid_streak = 0
    else:
        ms_since_valid = 0
        valid_streak = valid_streak + int(DT * 1000)

    # Firmware decides
    new_mode = ask_firmware(soc, rate, ms_since_valid, valid_streak)
    if new_mode != mode:
        changes.append((minute, mode, new_mode, soc, rate))
    mode = new_mode

    times_min.append(minute)
    soc_list.append(soc)
    rate_list.append(rate)
    mode_list.append(MODE_LEVEL[mode])
    t = t + DT

firmware.stdin.close()
firmware.wait()

# ---- Results ----
print(f"Mode changes: {len(changes)}")
for minute, old, new, level, spin in changes:
    print(f"  t = {minute:6.1f} min  {old:>9} -> {new:<9}  battery = {level:5.1f} %  spin = {spin:4.2f} deg/s")

# ---- Plot ----
fig, (ax1, ax2, ax3) = plt.subplots(3, 1, sharex=True, figsize=(10, 8))

ax1.plot(times_min, soc_list)
ax1.set_ylabel("Battery (%)")
ax1.set_ylim(0, 105)
ax1.grid(True)
ax1.set_title("Scenario: tumble after release, then a 2-minute sensor dropout")

ax2.plot(times_min, rate_list)

ax2.axhline(2.0, linestyle="--", color="red")
ax2.axhline(0.5, linestyle="--", color="green")
ax2.set_ylabel("Spin (deg/s)")
ax2.grid(True)

ax3.step(times_min, mode_list, where="post")
ax3.set_yticks(list(MODE_LEVEL.values()))
ax3.set_yticklabels(list(MODE_LEVEL.keys()))
ax3.set_xlabel("Time (minutes)")
ax3.grid(True)

plt.savefig("docs/scenario_tumble.png", dpi=150)
plt.show()