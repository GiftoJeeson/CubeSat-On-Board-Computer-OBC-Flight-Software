# Open questions

1. How does the satellite leave SAFE after faults that should not clear themselves? OBC-06 covers sensor dropouts only. A ground command (a later requirement) is still to be designed.
2. What should happen if sensor data is missing during BOOT? Currently BOOT is exempt from the timeout rule (OBC-04).
3. What should happen if the battery is low while in DETUMBLE? Currently low battery is only checked in NOMINAL, so a low battery during DETUMBLE is not handled.
4. Resolved for sensor dropouts by OBC-06 (see scenario_tumble.py).
5. The simulator step (10 s) is coarser than the 5 s sensor timeout in OBC-04, so the timeout cannot be tested precisely in simulation.
6. The spin decay in DETUMBLE is a placeholder, not a physical B-dot model.
7. An intermittent sensor could make the satellite flip between SAFE and NOMINAL. Consider limiting the number of automatic recoveries.
8. No rule re-enters DETUMBLE from NOMINAL or LOW_POWER if the spin rate rises. Found while testing the STM32 build: key d sets 3.5 deg/s, but the mode stays NOMINAL.