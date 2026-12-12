"""JDY-31B transparent-link frame codec used by the PC relay."""
from __future__ import annotations

from dataclasses import dataclass
import struct

FRAME_SIZE = 16
DATA = 0x11
RESET = 0x12


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


@dataclass(frozen=True)
class TiltFrame:
    kind: int
    sequence: int
    current: int
    peak: int
    valid: bool
    token: int


def encode(kind: int, token: int = 0) -> bytes:
    if kind not in (DATA, RESET) or not 0 <= token <= 0xFFFFFFFF:
        raise ValueError("invalid tilt frame")
    body = struct.pack("<2sBHHHBI", b"\xA5\x5A", kind, 0, 0, 0, 0, token)
    return body + struct.pack("<H", crc16(body))


class TiltStreamParser:
    """Incremental parser with CRC checks and bytewise resynchronization."""
    def __init__(self) -> None:
        self._buffer = bytearray()
        self._last_identity: tuple[int, int] | None = None

    def feed(self, chunk: bytes) -> list[TiltFrame]:
        self._buffer.extend(chunk)
        messages: list[TiltFrame] = []
        while len(self._buffer) >= FRAME_SIZE:
            if self._buffer[0:2] != b"\xA5\x5A":
                del self._buffer[0]
                continue
            body = bytes(self._buffer[:14])
            expected_crc, = struct.unpack_from("<H", self._buffer, 14)
            if crc16(body) != expected_crc:
                del self._buffer[0]
                continue
            _, kind, sequence, current, peak, valid, token = struct.unpack("<2sBHHHBI", body)
            if kind not in (DATA, RESET) or valid > 1 or current > 900 or peak > 900 or peak < current:
                del self._buffer[:FRAME_SIZE]
                continue
            if kind == RESET and (sequence or current or peak or valid or token == 0):
                del self._buffer[:FRAME_SIZE]
                continue
            del self._buffer[:FRAME_SIZE]
            if kind != DATA:
                continue
            identity = (sequence, token)
            if identity == self._last_identity:
                continue
            self._last_identity = identity
            messages.append(TiltFrame(kind, sequence, current, peak, bool(valid), token))
        if len(self._buffer) > FRAME_SIZE * 2:
            del self._buffer[:-FRAME_SIZE]
        return messages


def base_line(frame: TiltFrame) -> str:
    """ASCII line forwarded from PC Bluetooth COM to base USB COM."""
    return f"TILT,DATA,{frame.current},{frame.peak},{int(frame.valid)},{frame.token}"
