import subprocess
import sys

from groundlink import crc16, decode_hk

FIRMWARE = "sim/obc_host.exe"

# soc, spin, ms since valid data, valid streak (ms), mode the firmware should report
CASES = [
    (80.0, 0.0, 0, 0, "NOMINAL"),
    (20.0, 0.0, 0, 0, "LOW_POWER"),
    (35.0, 0.0, 0, 0, "LOW_POWER"),
    (45.0, 0.0, 0, 0, "NOMINAL"),
    (45.0, 0.0, 6000, 0, "SAFE"),
    (45.0, 3.0, 0, 60000, "DETUMBLE"),
]

failures = 0


def check(condition, text):
    global failures
    if condition:
        print(f"  ok    {text}")
    else:
        print(f"  FAIL  {text}")
        failures += 1


# 1. The independent CRC must match the published test value
print("CRC check")
check(crc16(b"123456789") == 0x29B1, "Python CRC gives 0x29B1 for '123456789'")


# 2. Run the C firmware and decode every packet it sends
firmware = subprocess.Popen(
    [FIRMWARE], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True
)

print("Telemetry from the C firmware")
last_packet = None
for soc, rate, ms, streak, expected in CASES:
    firmware.stdin.write(f"{soc} {rate} {ms} {streak}\n")
    firmware.stdin.flush()
    mode_text, hex_text = firmware.stdout.readline().split()
    packet = bytes.fromhex(hex_text)
    last_packet = packet

    info = decode_hk(packet)
    print(f"  sent soc={soc:5.1f} spin={rate:4.2f}  ->  {info}")
    check(mode_text == expected, f"mode is {expected}")
    check(info["mode"] == mode_text, "packet carries the same mode")
    check(abs(info["soc"] - soc) <= 0.05, "battery value survives the packet")
    check(abs(info["rate"] - rate) <= 0.005, "spin value survives the packet")

firmware.stdin.close()
firmware.wait()

# 3. A damaged packet must be rejected
print("Damaged packet")
damaged = bytearray(last_packet)
damaged[4] ^= 0x01          # flip one bit in the battery field
try:
    decode_hk(bytes(damaged))
    check(False, "damaged packet was rejected")

except ValueError as error:
    check(str(error) == "CRC mismatch", f"damaged packet rejected ({error})")

print()
if failures == 0:
    print("LINK TEST PASSED")
    sys.exit(0)
print(f"LINK TEST FAILED: {failures} problem(s)")
sys.exit(1)