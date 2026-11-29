# Requirements

## Operating modes

The satellite has these modes: BOOT, DETUMBLE, NOMINAL, LOW_POWER, SAFE.

## Requirements

| ID | Requirement |
|----|-------------|
| OBC-01 | After startup, the system shall enter DETUMBLE if the angular rate is above 2.0 deg/s, and NOMINAL otherwise. |
| OBC-02 | In NOMINAL, if battery state of charge falls below 30 percent, the system shall enter LOW_POWER. |
| OBC-03 | In LOW_POWER, the system shall return to NOMINAL only when state of charge rises above 40 percent. |
| OBC-04 | In any mode except BOOT, if no valid sensor data has been received for 5 seconds, the system shall enter SAFE. |
| OBC-05 | In DETUMBLE, when the angular rate falls below 0.5 deg/s, the system shall enter NOMINAL. |
| OBC-06 | In SAFE, once valid sensor data has been received continuously for at least 60 s, the system shall leave SAFE: to DETUMBLE if the angular rate exceeds 2.0 deg/s, otherwise to NOMINAL if state of charge is above 40 percent, otherwise to LOW_POWER. |
| OBC-07 | The system shall encode housekeeping telemetry as a packet: sync byte 0xA5, length, ID, payload (mode, battery in 0.1 percent, spin rate in 0.01 deg/s), and a CRC-16/CCITT-FALSE over all preceding bytes. |
| OBC-08 | The packet decoder shall reject any packet with a wrong sync byte, wrong length, bad CRC, or invalid content, and shall never read outside the buffer it is given. |