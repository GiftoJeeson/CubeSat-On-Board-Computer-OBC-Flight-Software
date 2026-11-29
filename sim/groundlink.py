import binascii

MODE_NAMES = ["BOOT", "DETUMBLE", "NOMINAL", "LOW_POWER", "SAFE"]
SYNC = 0xA5


def crc16(data):
    """CRC-16/CCITT-FALSE from Python's standard library, independent of the C code."""
    return binascii.crc_hqx(data, 0xFFFF)


def decode_hk(packet):
    """Decode one housekeeping packet. Returns a dictionary, or raises ValueError."""
    if len(packet) < 5:
        raise ValueError("packet too short")
    if packet[0] != SYNC:
        raise ValueError("bad sync byte")
    payload_len = packet[1]
    if len(packet) != 3 + payload_len + 2:
        raise ValueError("length mismatch")
    received = (packet[-2] << 8) | packet[-1]
    if crc16(packet[:-2]) != received:
        raise ValueError("CRC mismatch")
    if packet[2] != 0x01 or payload_len != 5:
        raise ValueError("unexpected packet type")
    if packet[3] >= len(MODE_NAMES):
        raise ValueError("invalid mode")
    soc = ((packet[4] << 8) | packet[5]) / 10.0
    rate = ((packet[6] << 8) | packet[7]) / 100.0
    return {"mode": MODE_NAMES[packet[3]], "soc": soc, "rate": rate}