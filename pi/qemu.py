"""Boot the FM-16 OS image in QEMU's Raspberry Pi 3 model and drive it with keys.

  python3 pi/qemu.py                      # boot, wait for the library, screenshot
  python3 pi/qemu.py --keys "down*8 ret" --wait 30 --shots 3
  python3 pi/qemu.py --keys "hold:a:20000 pause:2 unplug pause:3 shot plug"

Key steps: a QEMU key name ("ctrl-o", "down*3" repeats), "pause:S" waits,
"move:DX,DY" and "click" drive the mouse, "shot" takes a screenshot,
"hold:KEY:MS" presses a key and releases it after MS milliseconds, and
"unplug" / "plug" remove and re-attach the USB keyboard.

QEMU has no vc4 display or Pi audio, so this exercises the kernel, init, module
loading, the SD card, the fbdev display path, USB keyboard input and the emulator.
Screenshots and logs go to build-pi/qemu/.
"""
import argparse
import shutil
import socket
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build-pi"
CARD = OUT / "card"


def monitor(path, command):
    with socket.socket(socket.AF_UNIX) as s:
        s.connect(str(path))
        s.sendall(command.encode() + b"\n")
        time.sleep(0.3)


def shot(sock, png):
    ppm = png.with_suffix(".ppm")
    monitor(sock, f"screendump {ppm}")
    for _ in range(20):
        if ppm.exists() and ppm.stat().st_size:
            break
        time.sleep(0.2)
    time.sleep(0.3)
    try:
        from PIL import Image
        Image.open(ppm).save(png)
        ppm.unlink()
        print(png)
    except ImportError:
        print(ppm)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--boot-wait", type=float, default=45, help="seconds until the library is up")
    p.add_argument("--keys", default="", help='QEMU key names; "down*3" repeats, "pause:5" waits')
    p.add_argument("--wait", type=float, default=10, help="seconds after the keys")
    p.add_argument("--shots", type=int, default=1, help="screenshots, 5 s apart, at the end")
    p.add_argument("--fresh", action="store_true", help="start from a fresh copy of the image")
    p.add_argument("--set", action="append", default=[], metavar="NAME=VALUE",
                   help="append a line to FM16/fm16.txt on the test card")
    args = p.parse_args()
    work = OUT / "qemu"
    work.mkdir(parents=True, exist_ok=True)
    sd = work / "sd.img"
    if args.fresh or not sd.exists():
        shutil.copyfile(OUT / "FM-16-OS-RaspberryPi.img", sd)
    if args.set:
        settings = work / "fm16.txt"
        subprocess.run(["mcopy", "-o", "-i", f"{sd}@@4M", "::/FM16/fm16.txt", settings], check=True)
        with open(settings, "a") as f:
            f.write("".join(f"{line}\n" for line in args.set))
        subprocess.run(["mcopy", "-o", "-i", f"{sd}@@4M", settings, "::/FM16/fm16.txt"], check=True)
    sock = work / "monitor.sock"
    sock.unlink(missing_ok=True)
    cmdline = (CARD / "cmdline.txt").read_text().strip()
    # The Pi 3 model's first UART is the PL011 (ttyAMA0); QEMU lacks the vc4 display.
    cmdline = cmdline.replace("console=serial0,115200", "console=ttyAMA0,115200")
    cmdline += " module_blacklist=vc4"
    qemu = subprocess.Popen([
        "qemu-system-aarch64", "-M", "raspi3b", "-m", "1G", "-smp", "4",
        "-kernel", CARD / "kernel8.img", "-dtb", CARD / "bcm2710-rpi-3-b.dtb",
        "-initrd", CARD / "fm16os.cpio.gz", "-append", cmdline,
        "-drive", f"file={sd},if=sd,format=raw", "-device", "usb-kbd,id=kbd", "-device", "usb-mouse",
        "-display", "none", "-serial", f"file:{work / 'serial.log'}",
        "-monitor", f"unix:{sock},server,nowait"])
    try:
        time.sleep(args.boot_wait)
        if qemu.poll() is not None:
            sys.exit("QEMU exited early")
        n = 0
        for token in args.keys.split():
            if token.startswith("pause:"):
                time.sleep(float(token[6:]))
                continue
            if token.startswith("move:"):  # move:DX,DY in mouse counts
                monitor(sock, "mouse_move " + token[5:].replace(",", " "))
                time.sleep(0.25)
                continue
            if qemu.poll() is not None:
                print("QEMU powered off")
                break
            if token == "shot":  # screenshot now
                n += 1
                shot(sock, work / f"shot{n}.png")
                continue
            if token.startswith("hold:"):  # hold:KEY:MS; the release comes MS later
                _, key, ms = token.split(":")
                monitor(sock, f"sendkey {key} {ms}")
                continue
            if token == "unplug":
                monitor(sock, "device_del kbd")
                time.sleep(0.5)
                continue
            if token == "plug":
                monitor(sock, "device_add usb-kbd,id=kbd")
                time.sleep(1)
                continue
            if token.startswith("click"):
                monitor(sock, "mouse_button 1")
                time.sleep(0.4)
                monitor(sock, "mouse_button 0")
                time.sleep(0.25)
                continue
            key, _, count = token.partition("*")
            for _ in range(int(count or 1)):
                monitor(sock, f"sendkey {key} 120")
                time.sleep(0.25)
        time.sleep(args.wait)
        for i in range(args.shots if qemu.poll() is None else 0):
            n += 1
            shot(sock, work / f"shot{n}.png")
            if i + 1 < args.shots:
                time.sleep(5)
    finally:
        if qemu.poll() is None:
            try:
                monitor(sock, "quit")
            except OSError:
                pass
        qemu.wait(timeout=10)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:  # stopped by a caller; QEMU was already told to quit
        sys.exit(130)
