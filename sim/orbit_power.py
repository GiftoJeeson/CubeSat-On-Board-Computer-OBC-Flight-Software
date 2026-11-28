import numpy as np
import matplotlib.pyplot as plt

# ---- Assumptions (illustrative values, not from a real mission) ----
MU_EARTH = 3.986004418e14   # Earth's gravity constant, m^3/s^2
R_EARTH = 6371e3            # Earth radius, m
ALTITUDE = 500e3            # orbit height above ground, m

SOLAR_W = 7.0               # power from solar panels in sunlight, W
LOAD_W = 3.0                # power the satellite uses, W
BATTERY_WH = 20.0           # battery capacity, watt-hours
CHARGE_EFF = 0.9            # fraction of surplus power that is stored
START_SOC = 60.0            # starting battery level, percent

DT = 10.0                   # simulation time step, seconds
ORBITS = 6                  # how many orbits to simulate

# ---- Orbit ----
a = R_EARTH + ALTITUDE                                  # orbit radius from Earth's centre
period = 2 * np.pi * np.sqrt(a**3 / MU_EARTH)           # time for one orbit, seconds


def in_eclipse(theta):
    """True if the satellite is inside Earth's shadow.
    theta is the angle around the orbit, measured from the point facing the Sun."""
    behind_earth = np.cos(theta) < 0
    inside_shadow = abs(a * np.sin(theta)) < R_EARTH
    return bool(behind_earth and inside_shadow)


# ---- Simulation loop ----
times_min = []

soc_list = []
eclipse_list = []

soc = START_SOC
t = 0.0
while t <= ORBITS * period:
    theta = 2 * np.pi * t / period
    eclipse = in_eclipse(theta)

    generated = 0.0 if eclipse else SOLAR_W
    net = generated - LOAD_W
    if net > 0:
        net = net * CHARGE_EFF

    soc = soc + 100.0 * net * (DT / 3600.0) / BATTERY_WH
    soc = min(max(soc, 0.0), 100.0)

    times_min.append(t / 60.0)
    soc_list.append(soc)
    eclipse_list.append(eclipse)
    t = t + DT

# ---- Results ----
eclipse_minutes = sum(eclipse_list) * DT / 60.0 / ORBITS
print(f"Orbit period: {period / 60.0:.1f} min")
print(f"Eclipse per orbit: {eclipse_minutes:.1f} min")
print(f"Final battery level: {soc_list[-1]:.1f} %")

# ---- Plot ----
fig, (ax1, ax2) = plt.subplots(2, 1, sharex=True, figsize=(10, 6))
ax1.plot(times_min, soc_list)
ax1.set_ylabel("Battery level (%)")

ax1.set_ylim(0, 105)
ax1.grid(True)
ax1.set_title("Simulated CubeSat battery over 6 orbits")

ax2.fill_between(times_min, np.array(eclipse_list, dtype=float), step="post")
ax2.set_ylabel("In eclipse")
ax2.set_yticks([0, 1])
ax2.set_xlabel("Time (minutes)")

plt.savefig("docs/soc_plot.png", dpi=150)
plt.show()