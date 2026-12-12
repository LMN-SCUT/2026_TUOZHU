"""Inject an OLED tilt sample through the base USB/USART2 serial port."""
import argparse
import time
import serial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="base controller USB COM port, e.g. COM6")
    parser.add_argument("--current", type=int, default=123, help="0.1 degree units")
    parser.add_argument("--peak", type=int, default=187, help="0.1 degree units")
    parser.add_argument("--seconds", type=float, default=5)
    parser.add_argument("--invalid", action="store_true")
    args = parser.parse_args()
    if not (0 <= args.current <= args.peak <= 900):
        parser.error("require 0 <= current <= peak <= 900")
    with serial.Serial(args.port, 115200, timeout=0.05, write_timeout=0.5) as port:
        port.dtr = False
        port.rts = False
        deadline = time.monotonic() + args.seconds
        line = f"TILT,DATA,{args.current},{args.peak},{int(not args.invalid)},0\n".encode("ascii")
        while time.monotonic() < deadline:
            port.write(line)
            time.sleep(0.2)


if __name__ == "__main__":
    main()
