# Open questions

1. How does the satellite leave SAFE? Currently it stays in SAFE until a ground command is implemented.
2. What should happen if sensor data is missing during BOOT? Currently BOOT is exempt from the timeout rule (OBC-04).
3. What should happen if the battery is low while in DETUMBLE? Currently low battery is only checked in NOMINAL, so a low battery during DETUMBLE is not handled.