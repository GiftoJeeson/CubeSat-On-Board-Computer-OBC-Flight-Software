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
START_SOC = 50.0            # starting battery level, percent

# Power the satellite uses in each mode, in watts
LOAD_BY_MODE = {
    "BOOT": 3.0,
    "DETUMBLE": 4.0,
    "NOMINAL": 6.0,
    "LOW_POWER": 2.0,
    "SAFE": 1.5,
}
MODE_LEVEL = {"BOOT": 0, "DETUMBLE": 1, "NOMINAL": 2, "LOW_POWER": 3, "SAFE": 4}

DT = 10.0                   # time step, seconds
ORBITS = 8                  # number of orbits to simulate
FIRMWARE = "sim/obc_host.exe"   # the compiled C program

# ---- Orbit ----
a = R_EARTH + ALTITUDE
period = 2 * np.pi * np.sqrt(a**3 / MU_EARTH)



def in_eclipse(theta):
    behind_earth = np.cos(theta) < 0
    inside_shadow = abs(a * np.sin(theta)) < R_EARTH
    return bool(behind_earth and inside_shadow)


# ---- Start the C firmware as a separate program ----
try:
    firmware = subprocess.Popen(
        [FIRMWARE],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        text=True,
    )
except FileNotFoundError:
    raise SystemExit("Firmware program not found. Compile it first (see the step instructions).")


def ask_firmware(soc, rate_dps, ms_since_valid, ms_valid_streak=0):
    """Send the inputs to the C program and return the mode it answers with."""
    firmware.stdin.write(f"{soc:.3f} {rate_dps:.3f} {ms_since_valid} {ms_valid_streak}\n")
    firmware.stdin.flush()
    return firmware.stdout.readline().split()[0]


# ---- Closed-loop simulation ----
times_min = []
soc_list = []
mode_list = []
changes = []


soc = START_SOC
mode = "BOOT"
t = 0.0
while t <= ORBITS * period:
    theta = 2 * np.pi * t / period
    eclipse = in_eclipse(theta)

    # Physics: how the battery changes during this time step
    generated = 0.0 if eclipse else SOLAR_W
    net = generated - LOAD_BY_MODE[mode]
    if net > 0:
        net = net * CHARGE_EFF
    soc = soc + 100.0 * net * (DT / 3600.0) / BATTERY_WH
    soc = min(max(soc, 0.0), 100.0)

    # Firmware: decide the next mode (sensor data is always valid, no spin here)
    new_mode = ask_firmware(soc, 0.0, 0)
    if new_mode != mode:
        changes.append((t / 60.0, mode, new_mode, soc))
    mode = new_mode

    times_min.append(t / 60.0)
    soc_list.append(soc)
    mode_list.append(MODE_LEVEL[mode])
    t = t + DT

firmware.stdin.close()
firmware.wait()

# ---- Results ----
print(f"Mode changes: {len(changes)}")
for minute, old, new, level in changes:

    print(f"  t = {minute:6.1f} min   {old:>9} -> {new:<9}   battery = {level:5.1f} %")

# ---- Plot ----
fig, (ax1, ax2) = plt.subplots(2, 1, sharex=True, figsize=(10, 6))
ax1.plot(times_min, soc_list)
ax1.axhline(30, linestyle="--", color="red")
ax1.axhline(40, linestyle="--", color="green")
ax1.set_ylabel("Battery level (%)")
ax1.set_ylim(0, 105)
ax1.grid(True)
ax1.set_title("Closed loop: C firmware controlling the simulated satellite")

ax2.step(times_min, mode_list, where="post")
ax2.set_yticks(list(MODE_LEVEL.values()))
ax2.set_yticklabels(list(MODE_LEVEL.keys()))
ax2.set_xlabel("Time (minutes)")
ax2.grid(True)

plt.savefig("docs/closed_loop.png", dpi=150)
plt.show()