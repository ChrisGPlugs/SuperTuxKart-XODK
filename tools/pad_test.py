#!/usr/bin/env python3
"""Drive SuperTuxKart in xemu with a virtual controller, offscreen, and judge it from the serial log.

    pad_test.py ISO STEPS [--timeout SECONDS] [--kernel serial|release] [--fetch DRIVE:\\FOLDER] [--hdd IMAGE]

Boots ISO on OXOS (the serial kernel by default) as tools/xodk-run.sh does, with OXOS's uinput test pad bound to
controller port 1 (OXOS/tests/virtual_gamepad.py). No window is opened. STEPS, comma-separated, run in order:
  until:REGEX[:SECONDS]   wait until the serial log has a new line matching REGEX (default 120 s), else fail
  wait:SECONDS            wait
  press:BUTTON[:N]        press a button N times: A B X Y WHITE BLACK BACK START LS RS UP DOWN LEFT RIGHT LT RT
  hold:CONTROL:SECONDS    hold a button, a trigger (LT, RT: fully pulled) or a stick direction (LEFT_STICK_LEFT,
                          LEFT_STICK_RIGHT, LEFT_STICK_UP, LEFT_STICK_DOWN) for SECONDS, then let go
  hold+:CONTROL           press and keep holding; release:CONTROL lets go
Any OXOS crash line or "STK: FATAL" fails the run at once. Everything lands in $XODK_WS/logs/pad-<time>/.
--fetch copies the files of a folder on the virtual hard disk (e.g. E:\\UDATA\\53544B06, the log file's) into
<logs>/fetched/ once xemu has stopped, whatever the result. --hdd IMAGE boots with that disk image (made from OXOS's
xemu dashboard disk when it does not exist) and keeps it, so a run can see the files of the one before.
Exit codes: 0 every step passed, 3 crash or failed step, 4 overall timeout, 5 xemu died.
"""

import os
import re
import shutil
import signal
import subprocess
import sys
import time

WS = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OXOS = os.environ.get("XODK_TEST_OXOS", os.path.join(WS, "OXOS"))
sys.path.insert(0, os.path.join(OXOS, "tests"))
from virtual_gamepad import XEMU_PORT1_BINDING, VirtualPad, VPAD_VENDOR, VPAD_PRODUCT  # noqa: E402
from fatx import FATX  # noqa: E402
from qcow2 import Qcow2  # noqa: E402

CRASH = re.compile(r"^\*\*\* (bug check|fatal error|unhandled exception|unexpected exception|machine check|interrupt storm)"
                   r"|STK: FATAL")
BUTTONS = {"A": ("A", 1), "B": ("B", 1), "X": ("X", 1), "Y": ("Y", 1), "BLACK": ("RB", 1), "WHITE": ("LB", 1),
           "BACK": ("BACK", 1), "START": ("START", 1), "LS": ("LS", 1), "RS": ("RS", 1), "UP": ("HATY", -1),
           "DOWN": ("HATY", 1), "LEFT": ("HATX", -1), "RIGHT": ("HATX", 1), "LT": ("LT", 255), "RT": ("RT", 255),
           "LEFT_STICK_LEFT": ("LX", -32768), "LEFT_STICK_RIGHT": ("LX", 32767),
           "LEFT_STICK_UP": ("LY", -32768), "LEFT_STICK_DOWN": ("LY", 32767)}


class Log:
    """The serial log, read as it grows."""

    def __init__(self, path):
        self.path, self.pos, self.lines = path, 0, []

    def poll(self):
        with open(self.path, "rb") as f:
            f.seek(self.pos)
            data = f.read()
        cut = data.rfind(b"\n") + 1
        self.pos += cut
        new = data[:cut].decode("utf-8", "replace").splitlines()
        self.lines += new
        return new


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    iso, steps = os.path.abspath(sys.argv[1]), [s.strip() for s in sys.argv[2].split(",") if s.strip()]
    timeout = float(sys.argv[sys.argv.index("--timeout") + 1]) if "--timeout" in sys.argv else 900
    kernel = sys.argv[sys.argv.index("--kernel") + 1] if "--kernel" in sys.argv else "serial"
    fetch = sys.argv[sys.argv.index("--fetch") + 1] if "--fetch" in sys.argv else None
    hdd = os.path.abspath(sys.argv[sys.argv.index("--hdd") + 1]) if "--hdd" in sys.argv else None
    bios = os.path.join(OXOS, "build/kernel", "trace_basic" if kernel == "serial" else "release", "bios.bin")
    work = os.path.join(WS, "logs", "pad-" + time.strftime("%Y%m%d-%H%M%S"))
    os.makedirs(work)
    latest = os.path.join(WS, "logs", "latest")
    if os.path.islink(latest):
        os.remove(latest)
    os.symlink(work, latest)
    shutil.copy(bios, os.path.join(work, "bios.bin"))
    if hdd is None:
        hdd = os.path.join(work, "hdd.qcow2")
        shutil.copy(os.path.join(OXOS, "third_party/xemu_dashboard/xemu_dashboard.qcow2"), hdd)
    elif not os.path.exists(hdd):
        shutil.copy(os.path.join(OXOS, "third_party/xemu_dashboard/xemu_dashboard.qcow2"), hdd)
    with open(os.path.join(work, "xemu.toml"), "w") as f:
        f.write("[general]\nshow_welcome = false\nskip_boot_anim = true\n[sys.files]\n"
                f"flashrom_path = '{work}/bios.bin'\neeprom_path = '{work}/eeprom.bin'\n"
                f"hdd_path = '{hdd}'\ndvd_path = '{iso}'\n" + XEMU_PORT1_BINDING
                + "\n[net]\nenable = true\nbackend = 'nat'\n")
    serial = os.path.join(work, "serial.log")
    open(serial, "w").close()
    env = dict(os.environ, SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy", SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS="1",
               SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=f"0x{VPAD_VENDOR:04x}/0x{VPAD_PRODUCT:04x}")
    pad = VirtualPad()
    xemu = subprocess.Popen([os.environ.get("XODK_XEMU", os.path.expanduser("~/.local/bin/xemu")), "-config_path",
                             os.path.join(work, "xemu.toml"), "-device", "lpc47m157", "-serial", f"file:{serial}"],
                            stdout=open(os.path.join(work, "xemu.log"), "w"), stderr=subprocess.STDOUT,
                            stdin=subprocess.DEVNULL, env=env)
    with open(os.path.join(work, "xemu.pid"), "w") as f:
        f.write(str(xemu.pid))
    log = Log(serial)
    deadline = time.time() + timeout
    result = 0

    def tick(seconds):
        """Waits, failing on a crash line, xemu's exit or the overall timeout."""
        end = time.time() + seconds
        while True:
            for line in log.poll():
                if CRASH.search(line):
                    raise Failure(3, f"crash: {line}")
            if xemu.poll() is not None:
                raise Failure(5, "xemu exited")
            if time.time() > deadline:
                raise Failure(4, "overall timeout")
            if time.time() >= end:
                return
            time.sleep(0.1)

    mark = 0  # until: looks at the lines from here on (those that came during the steps before it, too)
    try:
        for step in steps:
            kind, _, arg = step.partition(":")
            if kind != "until":
                mark = len(log.lines)
            print(f"[step] {step}", flush=True)
            if kind == "until":
                pattern, _, secs = arg.rpartition(":") if re.search(r":\d+$", arg) else (arg, "", "")
                regex, limit = re.compile(pattern), time.time() + float(secs or 120)
                while not any(regex.search(l) for l in log.lines[mark:]):
                    if time.time() > limit:
                        raise Failure(3, f"no line matching '{pattern}' within {secs or 120} s")
                    tick(0.2)
                found = next(i for i in range(mark, len(log.lines)) if regex.search(log.lines[i]))
                print("        " + log.lines[found], flush=True)
                mark = found + 1
            elif kind == "wait":
                tick(float(arg))
            elif kind == "press":
                name, _, n = arg.partition(":")
                for _ in range(int(n or 1)):
                    pad.set(*BUTTONS[name])
                    tick(0.15)
                    pad.set(BUTTONS[name][0], 0)
                    tick(0.35)
            elif kind == "hold":
                name, _, secs = arg.partition(":")
                pad.set(*BUTTONS[name])
                tick(float(secs))
                pad.set(BUTTONS[name][0], 0)
                tick(0.2)
            elif kind == "hold+":
                pad.set(*BUTTONS[arg])
            elif kind == "release":
                pad.set(BUTTONS[arg][0], 0)
            else:
                raise Failure(3, f"unknown step {step}")
        print("[result] PASS")
    except Failure as e:
        result = e.code
        print(f"[result] FAIL ({e.code}): {e}")
    finally:
        if xemu.poll() is None:
            xemu.send_signal(signal.SIGTERM)
            try:
                xemu.wait(5)
            except subprocess.TimeoutExpired:
                xemu.kill()
                xemu.wait(5)
        pad.close()
        if fetch:
            fetch_folder(hdd, fetch, os.path.join(work, "fetched"))
        for name in ("xemu.pid", "hdd.qcow2"):
            if os.path.exists(os.path.join(work, name)):
                os.remove(os.path.join(work, name))
    print(f"[logs] {work}")
    sys.exit(result)


def fetch_folder(hdd, folder, target):
    """Copies the files (not the subfolders) of DRIVE:\\FOLDER on the disk image hdd into target."""
    drive, path = folder[0].upper(), folder[2:].strip("\\")
    disk = FATX(Qcow2(hdd), drive)
    entry = disk.lookup(path)
    if entry is None:
        print(f"[fetch] {folder}: not on the disk")
        return
    os.makedirs(target, exist_ok=True)
    for name, attr, first, size, _ in disk.listdir(entry[2]):
        if attr & 0x10:  # a folder
            continue
        with open(os.path.join(target, name), "wb") as f:
            f.write(disk.read_chain(first, size))
        print(f"[fetch] {folder}\\{name}: {size} bytes")


class Failure(Exception):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


if __name__ == "__main__":
    main()
