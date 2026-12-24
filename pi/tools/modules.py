"""Resolve the kernel modules FM-16 OS loads at boot, in dependency order."""
from pathlib import Path

# Drivers beyond the kernel's built-ins: display, audio, gamepads, power key, FAT charset.
# vc4's HDMI encoders read the monitor's EDID over I2C and defer binding until that bus
# exists: i2c-bcm2835 on the Pi 3 and Zero 2 W, i2c-brcmstb (ddc0/ddc1) on the Pi 4 and 5.
# Without them vc4 never creates /dev/dri/card*, after already displacing the firmware
# framebuffer, so the screen freezes on the boot console.
# Bluetooth: hci_uart binds the on-board radio (with btbcm and the firmware in
# /lib/firmware/brcm). cmac must load first: the kernel sets up pairing crypto
# (AES-CMAC) when the radio registers and cannot load it later without modprobe,
# and without it LE pairing is off ("Unable to create CMAC crypto context").
# Secure Connections pairing makes an ECDH key pair from the kernel's default
# random number generator, drbg (HMAC-SHA512, seeded by jitterentropy_rng,
# which hashes with SHA-3); without them the kernel answers every LE pairing
# with "unspecified reason".
# uhid lets pi/src/bluetooth.cpp create the HID device for each LE device; hidp
# runs classic HID devices; hid-apple and hid-magicmouse drive Apple's keyboards
# and Magic Mouse. pwm-fan runs the Pi 5 fan by temperature instead of full speed.
WANTED = ["nls_iso8859-1", "i2c-bcm2835", "i2c-brcmstb", "vc4", "snd-soc-hdmi-codec", "snd-bcm2835", "snd-usb-audio", "xpad", "hid-sony",
          "hid-playstation", "hid-nintendo", "hid-microsoft", "gpio_keys", "sha512", "sha3_generic",
          "jitterentropy_rng", "drbg", "cmac", "hci_uart", "uhid", "hidp",
          "hid-apple", "hid-magicmouse", "pwm-fan"]


def norm(name):
    return name.replace("-", "_")


def resolve(moddir):
    """Return relative module paths, each after every module it depends on."""
    deps, byname = {}, {}
    for line in (Path(moddir) / "modules.dep").read_text().splitlines():
        path, _, rest = line.partition(":")
        deps[path] = rest.split()
        byname[norm(Path(path).name.split(".ko")[0])] = path
    order, seen = [], set()

    def visit(path):
        if path in seen:
            return
        seen.add(path)
        for dep in reversed(deps[path]):
            visit(dep)
        order.append(path)
    for name in WANTED:
        visit(byname[norm(name)])
    # Some kernel builds include SCSI and mass storage statically.
    for name in ("scsi_mod","sd_mod","usb-storage","uas","vfat"):
        if norm(name) in byname:
            visit(byname[norm(name)])
    return order


if __name__ == "__main__":
    import sys
    for p in resolve(sys.argv[1]):
        print(p)
