#!/usr/bin/env python3
"""Read-only probe of the ENE 6K7750 ARGB controller (USB 0cf2:7750).
Reads group layout, the vendor tool's handshake registers, the per-group
mode/commit register blocks and dumps LED RAM to a JSON backup. Never writes."""
import json, sys, time
import usb.core, usb.util

VID, PID = 0x0CF2, 0x7750

def rd(dev, reg, n):
    return bytes(dev.ctrl_transfer(0xC0, 0x81, 0, reg, n, timeout=1000))

def main(out):
    dev = usb.core.find(idVendor=VID, idProduct=PID)
    if dev is None:
        sys.exit("controller not found")
    print("product:", usb.util.get_string(dev, dev.iProduct), "serial:", usb.util.get_string(dev, dev.iSerialNumber),
          "bcdDevice: %04x" % dev.bcdDevice)
    for reg, n in [(0xB500, 5), (0x4000, 1), (0x4001, 1), (0x0244, 1), (0xE0A1, 1), (0xE7A1, 1)]:
        print("reg %04X: %s" % (reg, rd(dev, reg, n).hex(" ")))
    ng = rd(dev, 0xE0A1, 1)[0]
    counts = []
    for g in range(ng):
        v = rd(dev, 0xE0A2 + 2 * g, 2)
        counts.append(v[0] << 8 | v[1])
    print("groups:", ng, "leds:", counts)
    for g in range(ng):
        print("group %d block %04X: %s" % (g, 0xE020 + 16 * g, rd(dev, 0xE020 + 16 * g, 16).hex(" ")))
    ram = {}
    base = 0xE300
    for g, n in enumerate(counts):
        data = b""
        for off in range(0, 3 * n, 96):
            data += rd(dev, base + off, min(96, 3 * n - off))
        ram[g] = {"base": "%04X" % base, "leds": n, "data": data.hex()}
        print("group %d RAM @%04X first 8 LEDs: %s" % (g, base, data[:24].hex(" ")))
        base += 3 * n
    json.dump({"time": time.strftime("%Y-%m-%dT%H:%M:%S"), "counts": counts, "ram": ram}, open(out, "w"), indent=1)
    print("backup written to", out)

if __name__ == "__main__":
    main(sys.argv[1])
