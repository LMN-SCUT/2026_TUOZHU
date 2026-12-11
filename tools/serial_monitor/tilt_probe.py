"""Inject valid/invalid telemetry into base PC11 using a 3.3 V USB-UART."""
import argparse
import binascii
import struct
import time
import serial


def frame(seq, current, peak, valid=1, token=0):
    payload = struct.pack("<2sBHHHBI", b"\xa5\x5a", 0x11, seq, current, peak, valid, token)
    return payload + struct.pack("<H", binascii.crc_hqx(payload, 0xffff))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--current", type=int, default=123, help="0.1 degree units")
    parser.add_argument("--peak", type=int, default=187, help="0.1 degree units")
    parser.add_argument("--seconds", type=float, default=5)
    parser.add_argument("--invalid", action="store_true")
    parser.add_argument("--bad-crc", action="store_true")
    parser.add_argument("--duplicate", action="store_true")
    parser.add_argument("--token", type=int, default=0, help="echo a manual RESET token")
    args = parser.parse_args()
    with serial.Serial(args.port, 9600, timeout=0.05) as port:
        port.dtr = False
        port.rts = False
        seq = 0
        deadline = time.monotonic() + args.seconds
        while time.monotonic() < deadline:
            packet = frame(seq, args.current, args.peak, int(not args.invalid), args.token)
            if args.bad_crc:
                packet = packet[:-1] + bytes([packet[-1] ^ 1])
            port.write(packet)
            if not args.duplicate:
                seq = (seq + 1) & 0xffff
            time.sleep(0.2)


if __name__ == "__main__":
    main()
