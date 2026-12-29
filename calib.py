#!/usr/bin/env python3
"""Colour-order calibration for the ENE 6K7750 ARGB controller (USB 0cf2:7750).

  calib.py lane <0|1|2>      every LED of every group gets only byte <lane> of its
                             3-byte slot at level 0x60; look at what colour each
                             header shows (fans, 12V strips, onboard LEDs)
  calib.py restore <backup>  write LED RAM back from a probe.py backup and put the
                             saved effect registers back (mode 0x18, speed 0x00)

Writes only LED RAM (0xE300..) and the per-group mode/speed/commit registers
(0xE021/0xE022/0xE02F + 16*g). Never touches anything else.
"""
import json, sys
import usb.core, usb.util

VID, PID = 0x0CF2, 0x7750

def rd(dev, reg, n):
    return bytes(dev.ctrl_transfer(0xC0, 0x81, 0, reg, n, timeout=1000))

def wr(dev, reg, data):
    dev.ctrl_transfer(0x40, 0x80, 0, reg, bytes(data), timeout=1000)

def layout(dev):
    ng = rd(dev, 0xE0A1, 1)[0]
    counts, bases, base = [], [], 0xE300
    for g in range(ng):
        v = rd(dev, 0xE0A2 + 2 * g, 2)
        counts.append(v[0] << 8 | v[1])
        bases.append(base)
        base += 3 * counts[-1]
    return counts, bases

def write_group(dev, base, g, raw, mode=0x01, speed=0x1B):
    for off in range(0, len(raw), 96):
        wr(dev, base + off, raw[off:off + 96])
    wr(dev, 0xE021 + 16 * g, [mode])
    wr(dev, 0xE022 + 16 * g, [speed])
    wr(dev, 0xE02F + 16 * g, [0x01])

def main():
    dev = usb.core.find(idVendor=VID, idProduct=PID)
    if dev is None or usb.util.get_string(dev, dev.iProduct) != "MS-ARGB":
        sys.exit("MS-ARGB controller not found")
    counts, bases = layout(dev)
    if sys.argv[1] == "lane":
        lane = int(sys.argv[2])
        assert lane in (0, 1, 2)
        for g, n in enumerate(counts):
            raw = bytearray(3 * n)
            for i in range(n):
                raw[3 * i + lane] = 0x60
            write_group(dev, bases[g], g, raw)
        print("lane", lane, "lit on groups", counts)
    elif sys.argv[1] == "restore":
        data = json.load(open(sys.argv[2]))
        assert data["counts"] == counts, "layout differs from the backup"
        for g in range(len(counts)):
            raw = bytes.fromhex(data["ram"][str(g)]["data"])
            # effect registers as read on 2026-12-22: E021 = 0x18 (or 0x00 on 12V groups), E022 = 0x00
            write_group(dev, bases[g], g, raw, mode=0x18 if g in (0, 1, 4) else 0x00, speed=0x00)
        print("restored", sum(counts), "LEDs and the effect registers")
    else:
        sys.exit(__doc__)

if __name__ == "__main__":
    main()
