# Protocol of the ENE 6K7750 as the driver uses it

From the two projects named in the README; layout, identification, byte order and the effect values below were read or
checked on a MAXSUN MS-Terminator B850M PRO (BIOS B3.0D) on 2026-12-22.

## Transfers

Vendor control transfers on endpoint 0. The device also has a HID interface; it plays no part, and no interface is claimed.

| | bmRequestType | bRequest | wValue | wIndex | Timeout |
|---|---|---|---|---|---|
| Read | `0xC0` | `0x81` | 0 | register | 1000 ms |
| Write | `0x40` | `0x80` | 0 | register | 1000 ms |

The Lian Li Uni Hub has the same VID:PID (`0cf2:7750`): tell them apart by the USB product string, `MS-ARGB`.

## Registers

`g` is the group, from 0.

| Register | Size | Access by the driver | Meaning |
|---|---|---|---|
| `E0A1` | 1 | read | number of groups (the driver accepts 1 to 8) |
| `E0A2 + 2g` | 2, big endian | read | number of LEDs in group g (the driver accepts up to 256) |
| `E300 …` | 3 per LED | write | LED RAM: the groups one after another |
| `E021 + 16g` | 1 | write | mode: `01` direct, `18` the hardware effect the board shipped with |
| `E022 + 16g` | 1 | write | speed: `1B` for direct, `00` as shipped |
| `E02F + 16g` | 1 | write | commit: `01`. Without it the write is acknowledged and nothing changes |
| `B500` | 5 | read | identification, shown as the version in OpenRGB |
| `E023 + 16g`, `E029 + 16g` | 1 | never | direction and brightness in the vendor's tool |
| `4000`, `4001`, `0244`, `E7A1` | 1 | never | read by the vendor's tool at its start; `probe.py` prints them |

The controller also has registers for fan PWM and speed. Nothing here writes them, and nothing should.

## A frame

For each group:

1. Write its LED RAM in pieces of at most 96 bytes.
2. Write `01` to `E021 + 16g`.
3. Write `1B` to `E022 + 16g`.
4. Write `01` to `E02F + 16g`.

A frame that is not sent again fades out after 1 to 2 minutes, so the driver repeats each group every second. On suspend
the controller leaves the bus and comes back: after a failed write the driver closes the device, looks for it every
1.5 s, by product string and serial number, reads the layout again, and writes only if it is the same as before.

## This board

| Group | LEDs | RAM | Effect block | What |
|---|---|---|---|---|
| 0 | 128 | `E300` | `E020` | ARGB header 1 |
| 1 | 128 | `E480` | `E030` | ARGB header 2 |
| 2 | 1 | `E600` | `E040` | 12V RGB header 1 |
| 3 | 1 | `E603` | `E050` | 12V RGB header 2 |
| 4 | 6 | `E606` | `E060` | onboard LEDs |

- Identification: `B500` = `71 43 ff 01 02`, `4000` = `77`, `4001` = `43`, `0244` = `a0`, `E7A1` = `00`.
- As shipped: mode `18` in groups 0, 1 and 4, `00` in the 12V groups, speed `00` in all.

## Byte order

`calib.py lane 0`, `1`, `2` gave red, blue, green on the fans: the ARGB headers take **R,B,G**. Both source projects say
the same.

Fans: one Deepcool FL12 SE (R-FL12SE-BKAPN1-G) on each header, 20 LEDs: 16 to 19 lit, 20 and above stayed dark.

**Assumed, not checked:** R,G,B on the 12V headers (nothing was connected) and R,B,G on the onboard LEDs (none fitted).
