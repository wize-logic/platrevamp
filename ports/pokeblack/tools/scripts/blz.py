#!/usr/bin/env python3
"""The backward LZ the SDK uses for the ARM9 and for overlays.

A compressed module keeps its head in the clear and its tail encoded, with a
footer at the very end saying where the encoded part starts and how much longer
the module gets once decoded. Decoding runs from the end towards the front.
"""

import struct
import sys


def looks_compressed(data):
    """A plain module's last words can hold anything, so the footer is checked."""
    if len(data) < 12:
        return False
    grow = struct.unpack_from("<I", data, len(data) - 4)[0]
    header = data[len(data) - 5]
    encoded = (struct.unpack_from("<I", data, len(data) - 8)[0] & 0xFFFFFF) - header
    return grow != 0 and 8 <= header <= 11 and 0 < encoded <= len(data) - header


def decode(data):
    if not looks_compressed(data):
        return bytes(data)

    grow = struct.unpack_from("<I", data, len(data) - 4)[0]
    header = data[len(data) - 5]
    encoded = (struct.unpack_from("<I", data, len(data) - 8)[0] & 0xFFFFFF) - header

    out = bytearray(data) + bytearray(grow)
    # Everything before the encoded region is already plain and stays put.
    read = len(data) - header          # one past the last encoded byte
    write = len(data) + grow           # one past the last decoded byte
    stop = len(data) - header - encoded

    flags, left = 0, 0
    while read > stop:
        if left == 0:
            read -= 1
            flags = out[read]
            left = 8
        left -= 1

        if not flags & 0x80:
            read -= 1
            write -= 1
            out[write] = out[read]
        else:
            # The pair is stored high byte last, since the encoder ran backwards.
            read -= 2
            pair = (out[read + 1] << 8) | out[read]
            length = (pair >> 12) + 3
            distance = (pair & 0xFFF) + 3
            for _ in range(length):
                write -= 1
                out[write] = out[write + distance]
        flags = (flags << 1) & 0xFF

    if write != stop:
        raise ValueError("decode ended at 0x%X, expected 0x%X" % (write, stop))
    return bytes(out)


def blz_decompress(data):
    """The name tools/scripts/compare_overlays.py imports it under."""
    return decode(data)


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: blz.py <in> <out>")
    data = open(sys.argv[1], "rb").read()
    out = decode(data)
    open(sys.argv[2], "wb").write(out)
    print("0x%X -> 0x%X bytes" % (len(data), len(out)))


if __name__ == "__main__":
    main()
