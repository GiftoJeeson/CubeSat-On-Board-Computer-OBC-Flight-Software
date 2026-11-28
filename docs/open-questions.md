# Open questions

1. How does the satellite leave SAFE? Currently it stays in SAFE until a ground command is implemented.
2. What should happen if sensor data is missing during BOOT? Currently BOOT is exempt from the timeout rule (OBC-04).
3. What should happen if the battery is low while in DETUMBLE? Currently low battery is only checked in NOMINAL, so a low battery during DETUMBLE is not handled.
4. Simulation (scenario_tumble.py) shows that a 2-minute sensor dropout leaves the satellite in SAFE permanently. A recovery rule or a ground command is needed.
5. The simulator step (10 s) is coarser than the 5 s sensor timeout in OBC-04, so the timeout cannot be tested precisely in simulation.
6. The spin decay in DETUMBLE is a placeholder, not a physical B-dot model.