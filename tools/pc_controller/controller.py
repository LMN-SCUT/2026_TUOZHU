"""Keyboard jog controller for the Cloud Ladder STM32 firmware (Windows)."""

from __future__ import annotations

import argparse
from contextlib import contextmanager
import ctypes
from functools import lru_cache
import queue
import secrets
import sys
import threading
import time
from ctypes import wintypes

try:
    import serial
except ImportError as exc:  # pragma: no cover - depends on the host environment
    raise SystemExit(
        "pyserial is missing. Install it with: "
        "py -m pip install -r tools/pc_controller/requirements.txt"
    ) from exc

from tilt_bridge import RESET, TiltFrame, TiltStreamParser, base_line, encode

BAUD_RATE = 115200
CONTROL_PERIOD_S = 0.100
POLL_PERIOD_S = 0.010
RATE_LIMIT_STEPS_S = 10000
# Default stays at the previously exercised 3200 steps/s; higher rates are opt-in.
RATE_STEP = 100
RATE_MIN = 100

VK_ESCAPE = 0x1B
VK_F2 = 0x71
VK_F3 = 0x72
VK_R = 0x52
VK_SPACE = 0x20
VK_UP = 0x26
VK_DOWN = 0x28
VK_A = 0x41
VK_D = 0x44
VK_S = 0x53
VK_W = 0x57
VK_PLUS = 0xBB        # 主键盘 =
VK_MINUS = 0xBD       # 主键盘 -
VK_ADD = 0x6B         # 小键盘 +
VK_SUBTRACT = 0x6D    # 小键盘 -

CONTROL_KEYS = (VK_UP, VK_DOWN, VK_W, VK_S, VK_A, VK_D)
POLLED_KEYS = CONTROL_KEYS + (VK_SPACE, VK_R, VK_PLUS, VK_MINUS, VK_ADD, VK_SUBTRACT)


@lru_cache(maxsize=None)
def windows_dll(name: str):
    return ctypes.WinDLL(name, use_last_error=True)


class PROCESSENTRY32W(ctypes.Structure):
    _fields_ = [
        ("dwSize", wintypes.DWORD),
        ("cntUsage", wintypes.DWORD),
        ("th32ProcessID", wintypes.DWORD),
        ("th32DefaultHeapID", ctypes.c_size_t),
        ("th32ModuleID", wintypes.DWORD),
        ("cntThreads", wintypes.DWORD),
        ("th32ParentProcessID", wintypes.DWORD),
        ("pcPriClassBase", wintypes.LONG),
        ("dwFlags", wintypes.DWORD),
        ("szExeFile", wintypes.WCHAR * 260),
    ]


def get_process_parent_map() -> dict[int, int]:
    """Return a Windows process-id to parent-process-id map."""
    kernel32 = windows_dll("kernel32")
    kernel32.CreateToolhelp32Snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
    kernel32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    kernel32.Process32FirstW.argtypes = [
        wintypes.HANDLE,
        ctypes.POINTER(PROCESSENTRY32W),
    ]
    kernel32.Process32FirstW.restype = wintypes.BOOL
    kernel32.Process32NextW.argtypes = [
        wintypes.HANDLE,
        ctypes.POINTER(PROCESSENTRY32W),
    ]
    kernel32.Process32NextW.restype = wintypes.BOOL
    kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel32.CloseHandle.restype = wintypes.BOOL
    snapshot = kernel32.CreateToolhelp32Snapshot(0x00000002, 0)
    invalid_handle = ctypes.c_void_p(-1).value
    if snapshot == invalid_handle:
        return {}

    parents: dict[int, int] = {}
    entry = PROCESSENTRY32W()
    entry.dwSize = ctypes.sizeof(entry)
    try:
        ok = kernel32.Process32FirstW(snapshot, ctypes.byref(entry))
        while ok:
            parents[int(entry.th32ProcessID)] = int(entry.th32ParentProcessID)
            ok = kernel32.Process32NextW(snapshot, ctypes.byref(entry))
    finally:
        kernel32.CloseHandle(snapshot)
    return parents


def get_terminal_process_ids() -> set[int]:
    """Find this controller and its ancestors for terminal-focus checking."""
    parents = get_process_parent_map()
    process_ids: set[int] = set()
    kernel32 = windows_dll("kernel32")
    kernel32.GetCurrentProcessId.restype = wintypes.DWORD
    current = int(kernel32.GetCurrentProcessId())
    for _ in range(16):
        if current <= 0 or current in process_ids:
            break
        process_ids.add(current)
        current = parents.get(current, 0)
    return process_ids


def console_is_foreground(terminal_process_ids: set[int]) -> bool:
    """Only accept movement keys while this terminal's host is focused."""
    kernel32 = windows_dll("kernel32")
    user32 = windows_dll("user32")
    kernel32.GetConsoleWindow.restype = wintypes.HWND
    user32.GetForegroundWindow.restype = wintypes.HWND
    user32.GetWindowThreadProcessId.argtypes = [
        wintypes.HWND,
        ctypes.POINTER(wintypes.DWORD),
    ]
    user32.GetWindowThreadProcessId.restype = wintypes.DWORD
    console_window = kernel32.GetConsoleWindow()
    foreground_window = user32.GetForegroundWindow()
    if not foreground_window:
        return False
    if console_window and foreground_window == console_window:
        return True

    foreground_pid = wintypes.DWORD()
    user32.GetWindowThreadProcessId(foreground_window, ctypes.byref(foreground_pid))
    return int(foreground_pid.value) in terminal_process_ids


def key_is_down(virtual_key: int) -> bool:
    user32 = windows_dll("user32")
    user32.GetAsyncKeyState.argtypes = [ctypes.c_int]
    user32.GetAsyncKeyState.restype = ctypes.c_short
    return bool(user32.GetAsyncKeyState(virtual_key) & 0x8000)


def signed_jog(positive: bool, negative: bool, rate: int) -> int:
    if positive == negative:
        return 0
    return rate if positive else -rate


def calculate_speeds(keys_down: set[int], rates: tuple[int, int, int]) -> tuple[int, int, int]:
    """Map arrows/WASD to elevation, extension, and reel signed step rates."""
    elevation = signed_jog(VK_UP in keys_down, VK_DOWN in keys_down, rates[0])
    extension = signed_jog(VK_W in keys_down, VK_S in keys_down, rates[1])
    reel = signed_jog(VK_D in keys_down, VK_A in keys_down, rates[2])
    if VK_SPACE in keys_down:
        return (0, 0, 0)
    return (elevation, extension, reel)


def update_space_stop_latch(latched: bool, keys_down: set[int]) -> bool:
    if VK_SPACE in keys_down:
        return True
    if latched and not any(key in keys_down for key in CONTROL_KEYS):
        return False
    return latched


def positive_rate(value: str) -> int:
    rate = int(value)
    if not 1 <= rate <= RATE_LIMIT_STEPS_S:
        raise argparse.ArgumentTypeError(
            f"rate must be between 1 and {RATE_LIMIT_STEPS_S} steps/s"
        )
    return rate


def parse_target_value(prompt: str, minimum: int, maximum: int) -> int:
    while True:
        try:
            value = int(input(prompt).strip())
        except ValueError:
            print("Enter a whole number in millimeters.")
            continue
        if minimum <= value <= maximum:
            return value
        print(f"Enter a value from {minimum} to {maximum} mm.")


@contextmanager
def open_controller_ports(base_name: str, tilt_name: str | None):
    """Open the required base USB port and optional JDY Bluetooth port."""
    with serial.Serial(base_name, BAUD_RATE, timeout=0.05, write_timeout=0.5) as base_port:
        try:
            # H60 DTR is wired to the automatic ISP circuit.
            base_port.dtr = False
            base_port.rts = False
        except Exception:
            pass
        if tilt_name:
            try:
                tilt_serial = serial.Serial(tilt_name, 9600, timeout=0.05, write_timeout=0.5)
            except (serial.SerialException, OSError) as exc:
                print(f"Bluetooth tilt port {tilt_name} unavailable; keyboard control will continue: {exc}")
                yield base_port, None
                return
            with tilt_serial as tilt_port:
                try:
                    tilt_port.dtr = False
                    tilt_port.rts = False
                except Exception:
                    pass
                yield base_port, tilt_port
        else:
            yield base_port, None


def read_tilt_stream(
    port: serial.Serial,
    stop_event: threading.Event,
    tilt_queue: queue.Queue[TiltFrame | str],
) -> None:
    parser = TiltStreamParser()
    while not stop_event.is_set():
        try:
            chunk = port.read(64)
        except (serial.SerialException, OSError) as exc:
            tilt_queue.put(f"SERIAL_ERROR,{exc}")
            return
        if chunk:
            for frame in parser.feed(chunk):
                tilt_queue.put(frame)


def forward_tilt_updates(
    tilt_queue: queue.Queue[TiltFrame | str],
    base_port: serial.Serial,
) -> bool:
    """Forward queued tilt data; return false if the optional BT link failed."""
    while True:
        try:
            item = tilt_queue.get_nowait()
        except queue.Empty:
            return True
        if isinstance(item, str):
            if item.startswith("SERIAL_ERROR,"):
                print(f"Bluetooth tilt link lost; keyboard control continues: {item.removeprefix('SERIAL_ERROR,')}")
                return False
            continue
        send_line(base_port, base_line(item))


def read_serial_lines(
    port: serial.Serial,
    stop_event: threading.Event,
    rx_queue: queue.Queue[str],
) -> None:
    while not stop_event.is_set():
        try:
            raw_line = port.readline()
        except (serial.SerialException, OSError) as exc:
            rx_queue.put(f"SERIAL_ERROR,{exc}")
            stop_event.set()
            return
        if raw_line:
            rx_queue.put(raw_line.decode("ascii", errors="replace").strip())


def send_line(port: serial.Serial, line: str) -> None:
    port.write((line + "\n").encode("ascii"))


def send_and_wait(
    port: serial.Serial,
    rx_queue: queue.Queue[str],
    command: str,
    expected_response: str,
    timeout_s: float = 1.0,
) -> bool:
    send_line(port, command)
    deadline = time.monotonic() + timeout_s
    last_not_remote_reported = False
    while time.monotonic() < deadline:
        try:
            line = rx_queue.get(timeout=min(0.05, max(0.0, deadline - time.monotonic())))
        except queue.Empty:
            continue
        if line == expected_response:
            return True
        if line.startswith("SERIAL_ERROR,"):
            raise serial.SerialException(line.removeprefix("SERIAL_ERROR,"))
        if line.startswith("NACK,"):
            command_kind = command.split(",", 1)[0]
            expected_sequence = command.split(",")[1] if command_kind == "CTRL" else None
            is_command_nack = line.startswith(f"NACK,{command_kind},")
            is_control_nack = (
                expected_sequence is not None
                and line.startswith(f"NACK,{expected_sequence},")
            )
            if is_command_nack or is_control_nack or line.startswith("NACK,FRAME,"):
                print(f"MCU rejected {command}: {line}")
                return False
            print(f"MCU: {line}")
            continue
        if line.startswith("NACK,") and line.endswith(",NOT_REMOTE"):
            if not last_not_remote_reported:
                print("MCU was IDLE; waiting for mode acknowledgement before sending control frames.")
                last_not_remote_reported = True
            continue
        print(f"MCU: {line}")
    return False


def send_control(
    port: serial.Serial,
    sequence: int,
    speeds: tuple[int, int, int],
) -> int:
    send_line(port, f"CTRL,{sequence},{speeds[0]},{speeds[1]},{speeds[2]}")
    return (sequence + 1) & 0xFFFF


def send_control_and_wait(
    port: serial.Serial,
    rx_queue: queue.Queue[str],
    sequence: int,
    speeds: tuple[int, int, int],
) -> tuple[int, bool]:
    next_sequence = send_control(port, sequence, speeds)
    acknowledged = send_and_wait(
        port,
        rx_queue,
        f"CTRL,{sequence},{speeds[0]},{speeds[1]},{speeds[2]}",
        f"ACK,{sequence},REMOTE",
    )
    return next_sequence, acknowledged


def send_mode_with_retry(
    port: serial.Serial,
    rx_queue: queue.Queue[str],
    mode: str,
    attempts: int = 3,
) -> bool:
    for attempt in range(attempts):
        if send_and_wait(port, rx_queue, f"MODE,{mode}", f"ACK,MODE,{mode}"):
            return True
        if attempt + 1 < attempts:
            print(f"Retrying MODE,{mode} ({attempt + 2}/{attempts})...")
            time.sleep(0.05)
    return False


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Hold keyboard keys to jog the three Cloud Ladder stepper axes."
    )
    parser.add_argument("port", help="base controller USB serial port, for example COM6")
    parser.add_argument("--tilt-port", help="JDY-31B Bluetooth outgoing COM port, for example COM9")
    parser.add_argument("--elevation-rate", type=positive_rate, default=3200,
                        help="仰角 jog speed in steps/s (default: 3200)")
    parser.add_argument("--extension-rate", type=positive_rate, default=3200,
                        help="伸缩 jog speed in steps/s (default: 3200)")
    parser.add_argument("--reel-rate", type=positive_rate, default=3200,
                        help="收线 jog speed in steps/s (default: 3200)")
    return parser.parse_args()


def run() -> int:
    if sys.platform != "win32":
        print("This command-line controller currently supports Windows only.", file=sys.stderr)
        return 2

    args = parse_args()
    rates = (args.elevation_rate, args.extension_rate, args.reel_rate)
    terminal_process_ids = get_terminal_process_ids()
    rx_queue: queue.Queue[str] = queue.Queue()
    tilt_queue: queue.Queue[TiltFrame | str] = queue.Queue()
    stop_event = threading.Event()
    sequence = 0
    current_speeds = (0, 0, 0)
    require_release = True
    space_stop_latched = False
    idle_paused = False
    idle_jog_warning_shown = False
    prev_f3 = False
    prev_rate_up = False
    prev_rate_down = False

    print(f"Opening base USB {args.port} at {BAUD_RATE} 8N1...")
    if args.tilt_port:
        print(f"Opening JDY-31B Bluetooth SPP {args.tilt_port} at 9600 8N1...")
    else:
        print("Tilt bridge disabled; pass --tilt-port COMx to enable Bluetooth relay.")
    print("Hold ↑/↓: 仰角 | W/S: 伸缩 | D/A: 收线 | Space: stop all")
    print("F2: set/change OLED target H/D | F3: reset peak tilt | Esc: stop and wait | R: resume remote")
    print("+/-: raise/lower speed by {} steps/s (max {})".format(RATE_STEP, RATE_LIMIT_STEPS_S))
    print("Rates (steps/s): elevation={}, extension={}, reel={}".format(*rates))
    print("Keys are active only while this terminal is focused. Physical directions need calibration.")
    print("Release all jog keys once to arm the keyboard controls.")

    try:
        with open_controller_ports(args.port, args.tilt_port) as (port, tilt_port):
            # Allow boards that reset on serial-port open to finish booting.
            time.sleep(1.0)
            port.reset_input_buffer()
            reader = threading.Thread(
                target=read_serial_lines,
                args=(port, stop_event, rx_queue),
                daemon=True,
            )
            reader.start()
            if tilt_port is not None:
                tilt_reader = threading.Thread(
                    target=read_tilt_stream,
                    args=(tilt_port, stop_event, tilt_queue),
                    daemon=True,
                )
                tilt_reader.start()
            else:
                tilt_reader = None

            try:
                # 等待 MCU 进入运行状态。用户中途按 RESET 也能接上。
                print("Waiting for the MCU... (press the board RESET button if it stays silent)")
                wait_deadline = time.monotonic() + 90.0
                alive = False
                while time.monotonic() < wait_deadline:
                    if send_and_wait(port, rx_queue, "MODE,IDLE", "ACK,MODE,IDLE", timeout_s=1.0):
                        alive = True
                        break
                if not alive:
                    raise serial.SerialException(
                        "No ACK from the board. Check 12V power, then press RESET and try again."
                    )
                print("MCU is alive.")
                if not send_mode_with_retry(port, rx_queue, "REMOTE", attempts=5):
                    raise serial.SerialException("No ACK received for initial MODE,REMOTE.")

                next_control_at = time.monotonic()
                while not stop_event.is_set():
                    if tilt_port is not None and not forward_tilt_updates(tilt_queue, port):
                        tilt_port = None
                        print("Tilt display and F3 reset are unavailable until restart; USB keyboard control remains active.")
                    focused = console_is_foreground(terminal_process_ids)
                    keys_down = {key for key in POLLED_KEYS if key_is_down(key)}
                    space_stop_latched = update_space_stop_latch(space_stop_latched, keys_down)

                    rate_up = (VK_PLUS in keys_down) or (VK_ADD in keys_down)
                    rate_down = (VK_MINUS in keys_down) or (VK_SUBTRACT in keys_down)
                    if focused and rate_up and not prev_rate_up:
                        rates = tuple(min(RATE_LIMIT_STEPS_S, r + RATE_STEP) for r in rates)
                        print("Rates (steps/s): elevation={}, extension={}, reel={}".format(*rates))
                    if focused and rate_down and not prev_rate_down:
                        rates = tuple(max(RATE_MIN, r - RATE_STEP) for r in rates)
                        print("Rates (steps/s): elevation={}, extension={}, reel={}".format(*rates))
                    prev_rate_up = rate_up
                    prev_rate_down = rate_down

                    f3_pressed = key_is_down(VK_F3)
                    refresh_tilt = focused and f3_pressed and not prev_f3
                    prev_f3 = f3_pressed
                    if refresh_tilt:
                        if tilt_port is None:
                            print("Tilt bridge is disabled. Restart with --tilt-port COMx.")
                            time.sleep(0.15)
                            continue
                        require_release = True
                        current_speeds = (0, 0, 0)
                        if not idle_paused:
                            sequence, _ = send_control_and_wait(port, rx_queue, sequence, current_speeds)
                        if not send_mode_with_retry(port, rx_queue, "IDLE"):
                            print("Could not confirm IDLE; tilt refresh cancelled.")
                            continue
                        idle_paused = True
                        token = secrets.randbelow(0xFFFFFFFF) + 1
                        while True:
                            try:
                                tilt_queue.get_nowait()
                            except queue.Empty:
                                break
                        deadline = time.monotonic() + 6.0
                        next_reset_send = 0.0
                        reset_confirmed = False
                        try:
                            while time.monotonic() < deadline and not stop_event.is_set():
                                now = time.monotonic()
                                if now >= next_reset_send:
                                    tilt_port.write(encode(RESET, token))
                                    next_reset_send = now + 0.3
                                try:
                                    item = tilt_queue.get(timeout=0.05)
                                except queue.Empty:
                                    continue
                                if isinstance(item, str):
                                    if item.startswith("SERIAL_ERROR,"):
                                        raise serial.SerialException(item.removeprefix("SERIAL_ERROR,"))
                                    continue
                                send_line(port, base_line(item))
                                if item.token == token:
                                    reset_confirmed = True
                                    break
                        except (serial.SerialException, OSError) as exc:
                            tilt_port = None
                            print(f"Bluetooth tilt link lost during F3; keyboard control is available: {exc}")
                        if reset_confirmed:
                            print("Peak tilt refreshed by ladder MCU. Press R to resume motion.")
                        else:
                            print("Tilt refresh not confirmed. Check JDY link; press F3 to retry.")
                        next_control_at = time.monotonic()
                        continue

                    if focused and idle_paused and key_is_down(VK_R):
                        if send_mode_with_retry(port, rx_queue, "REMOTE"):
                            idle_paused = False
                            require_release = True
                            next_control_at = time.monotonic()
                            print("Remote mode resumed; release R and all jog keys to arm controls.")
                        else:
                            print("Could not resume remote mode; press R to retry.")
                        time.sleep(0.15)
                        continue

                    if not focused:
                        require_release = True
                        new_speeds = (0, 0, 0)
                    elif idle_paused:
                        new_speeds = (0, 0, 0)
                        if any(key in keys_down for key in CONTROL_KEYS):
                            if not idle_jog_warning_shown:
                                print("IDLE: jog keys ignored. Press R to resume remote mode.")
                                idle_jog_warning_shown = True
                        else:
                            idle_jog_warning_shown = False
                    elif require_release:
                        if not keys_down and not key_is_down(VK_F2) and not key_is_down(VK_F3) and not key_is_down(VK_ESCAPE):
                            require_release = False
                        new_speeds = (0, 0, 0)
                    elif space_stop_latched:
                        new_speeds = (0, 0, 0)
                    else:
                        new_speeds = calculate_speeds(keys_down, rates)

                    if focused and not idle_paused and not require_release and key_is_down(VK_ESCAPE):
                        current_speeds = (0, 0, 0)
                        sequence, _ = send_control_and_wait(
                            port, rx_queue, sequence, current_speeds
                        )
                        if send_mode_with_retry(port, rx_queue, "IDLE"):
                            idle_paused = True
                            require_release = True
                            space_stop_latched = False
                            idle_jog_warning_shown = False
                            print("Stopped; STM32 is in IDLE. Press R to resume remote mode or Ctrl+C to exit.")
                        else:
                            require_release = True
                            print("Could not confirm IDLE; controls remain stopped. Release keys, then press Esc to retry.")
                        time.sleep(0.15)
                        continue

                    if focused and not idle_paused and not require_release and key_is_down(VK_F2):
                        require_release = True
                        current_speeds = (0, 0, 0)
                        sequence, _ = send_control_and_wait(
                            port, rx_queue, sequence, current_speeds
                        )
                        if not send_mode_with_retry(port, rx_queue, "IDLE"):
                            current_speeds = (0, 0, 0)
                            print("Could not confirm IDLE; target input cancelled. Release keys and press F2 to retry.")
                            time.sleep(0.15)
                            continue
                        print("Enter the new display target. Motors are stopped while setting it.")
                        height_mm = parse_target_value("Target height H (0-1600 mm): ", 0, 1600)
                        span_mm = parse_target_value("Target span D (400-1400 mm): ", 400, 1400)
                        while True:
                            expected_target_ack = f"ACK,TARGET,{height_mm},{span_mm}"
                            target_acknowledged = send_and_wait(
                                port, rx_queue,
                                f"TARGET,{height_mm},{span_mm}",
                                expected_target_ack,
                            )
                            if target_acknowledged:
                                break
                            print("Target update was rejected or timed out. Enter new values and retry.")
                            height_mm = parse_target_value("Target height H (0-1600 mm): ", 0, 1600)
                            span_mm = parse_target_value("Target span D (400-1400 mm): ", 400, 1400)
                        if not send_mode_with_retry(port, rx_queue, "REMOTE"):
                            idle_paused = True
                            idle_jog_warning_shown = False
                            print("Target was saved, but REMOTE was not acknowledged. Press R to retry.")
                            time.sleep(0.15)
                            continue
                        next_control_at = time.monotonic()
                        if target_acknowledged:
                            print(f"Target set to H={height_mm} mm, D={span_mm} mm; remote mode resumed.")
                        time.sleep(0.15)
                        continue

                    if new_speeds != current_speeds:
                        print("Jog steps/s: elevation={}, extension={}, reel={}".format(*new_speeds))
                        current_speeds = new_speeds

                    now = time.monotonic()
                    if not idle_paused and now >= next_control_at:
                        sequence = send_control(port, sequence, current_speeds)
                        next_control_at = now + CONTROL_PERIOD_S

                    while True:
                        try:
                            line = rx_queue.get_nowait()
                        except queue.Empty:
                            break
                        if not (line.startswith("ACK,") and line.endswith(",REMOTE")):
                            if not (line.startswith("NACK,") and line.endswith(",NOT_REMOTE")):
                                print(f"MCU: {line}")
                        if line.startswith("NACK,") and line.endswith(",NOT_REMOTE"):
                            current_speeds = (0, 0, 0)
                            require_release = True
                            print("MCU is IDLE; synchronizing REMOTE mode before resuming.")
                            if not send_and_wait(
                                port, rx_queue, "MODE,REMOTE", "ACK,MODE,REMOTE"
                            ):
                                raise serial.SerialException("MCU did not acknowledge REMOTE mode recovery.")
                            next_control_at = time.monotonic()
                            break
                        if line == "STATE,IDLE,TIMEOUT":
                            current_speeds = (0, 0, 0)
                            require_release = True
                            if not send_and_wait(
                                port, rx_queue, "MODE,REMOTE", "ACK,MODE,REMOTE"
                            ):
                                raise serial.SerialException("MCU timeout recovery failed to enter REMOTE.")

                    time.sleep(POLL_PERIOD_S)
            finally:
                if not idle_paused:
                    try:
                        send_line(port, "MODE,IDLE")
                        port.flush()
                        time.sleep(0.05)
                    except (serial.SerialException, OSError):
                        pass
                stop_event.set()
                reader.join(timeout=0.2)
                if tilt_reader is not None:
                    tilt_reader.join(timeout=0.2)
        print("Controller closed; STM32 returned to IDLE.")
        return 0
    except serial.SerialException as exc:
        print(f"Serial error: {exc}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nInterrupted; closing serial port.")
        return 130


if __name__ == "__main__":
    import os
    import traceback

    try:
        _exit_code = run()
    except SystemExit:
        raise
    except BaseException:
        # 崩溃时把完整堆栈写到脚本同目录，便于排查
        _log_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "controller_error.log")
        with open(_log_path, "w", encoding="utf-8") as _fh:
            traceback.print_exc(file=_fh)
        raise
    raise SystemExit(_exit_code)
