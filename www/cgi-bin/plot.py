#!/usr/bin/env python3
import math
import os
import struct
import sys
import urllib.parse
import zlib


def parse_float(value, default, min_val, max_val):
    try:
        num = float(value)
    except (TypeError, ValueError):
        return default
    if num != num or num < min_val or num > max_val:
        return default
    return num


def png_chunk(chunk_type, data):
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def make_sine_png(width, height, freq, amp):
    # Fond blanc (RGB)
    bg = (255, 255, 255)
    axis_color = (200, 205, 215)
    curve_color = (30, 95, 190)

    grid = [[bg for _ in range(width)] for _ in range(height)]

    # Axe horizontal au milieu
    mid_y = height // 2
    for x in range(width):
        grid[mid_y][x] = axis_color

    # Tracé de y = amp * sin(freq * x) sur [0, 2*pi]
    prev_px = None
    prev_py = None
    for px in range(width):
        norm_x = px / max(1, width - 1)
        x_val = norm_x * 2.0 * math.pi
        y_val = amp * math.sin(freq * x_val)

        # Normalisation sur [-10.0, 10.0] (borne max de amp)
        norm_y = max(-1.0, min(1.0, y_val / 10.0))
        py = int(round(mid_y - norm_y * (height * 0.42)))
        py = max(0, min(height - 1, py))

        if prev_py is not None:
            y_start, y_end = sorted((prev_py, py))
            for y_step in range(y_start, y_end + 1):
                for dy in (-1, 0, 1):
                    yy = y_step + dy
                    if 0 <= yy < height:
                        grid[yy][px] = curve_color
        else:
            for dy in (-1, 0, 1):
                yy = py + dy
                if 0 <= yy < height:
                    grid[yy][px] = curve_color

        prev_px = px
        prev_py = py

    # Encodage des scanlines (filtre 0 = None par ligne)
    raw_rows = bytearray()
    for row in grid:
        raw_rows.append(0)
        for r, g, b in row:
            raw_rows.extend((r, g, b))

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(raw_rows), level=6)

    png = bytearray(b"\x89PNG\r\n\x1a\n")
    png.extend(png_chunk(b"IHDR", ihdr))
    png.extend(png_chunk(b"IDAT", idat))
    png.extend(png_chunk(b"IEND", b""))
    return bytes(png)


def main():
    query_string = os.environ.get("QUERY_STRING", "")
    params = urllib.parse.parse_qs(query_string, keep_blank_values=False)

    freq = parse_float(params.get("freq", ["2.0"])[0], 2.0, 0.5, 20.0)
    amp = parse_float(params.get("amp", ["3.0"])[0], 3.0, 0.1, 10.0)

    data = make_sine_png(640, 360, freq, amp)

    sys.stdout.write("Status: 200 OK\r\n")
    sys.stdout.write("Content-Type: image/png\r\n")
    sys.stdout.write(f"Content-Length: {len(data)}\r\n")
    sys.stdout.write("\r\n")
    sys.stdout.flush()

    sys.stdout.buffer.write(data)
    sys.stdout.buffer.flush()


if __name__ == "__main__":
    main()