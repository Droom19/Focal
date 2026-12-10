"""Generates Focal's binary assets with the Python standard library only.

Outputs (relative to the project root):
  resources/icons/focal.ico   multi-size app icon (used by the .rc file)
  resources/icons/focal.png   256 px icon (window / taskbar icon at runtime)
  resources/icons/check.png   white check mark for checkboxes
  resources/sounds/chime.wav  soft two-note chime played when a stage ends
  resources/sounds/*.wav      11 alternative alarm sounds (bell, marimba, harp...)
"""
import math
import os
import struct
import wave
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICONS = os.path.join(ROOT, "resources", "icons")
SOUNDS = os.path.join(ROOT, "resources", "sounds")

SLATE = (0x5B, 0x7A, 0x99)
WAX = (0xF6, 0xF8, 0xF7)
PLATE = (0xD6, 0xE0, 0xEA)
WICK = (0x2E, 0x3A, 0x40)
AMBER = (0xE0, 0xA0, 0x40)
CORE = (0xF8, 0xD5, 0x8A)


# ---------------------------------------------------------------- shapes
def in_round_rect(x, y, x0, y0, x1, y1, r):
    if x < x0 or x > x1 or y < y0 or y > y1:
        return False
    cx = min(max(x, x0 + r), x1 - r)
    cy = min(max(y, y0 + r), y1 - r)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def in_flame(x, y, cx, tip_y, base_y, r):
    """Teardrop: a circle at the base plus a curved point up to the tip."""
    if (x - cx) ** 2 + (y - base_y) ** 2 <= r * r:
        return True
    if tip_y <= y <= base_y:
        t = (y - tip_y) / (base_y - tip_y)
        return abs(x - cx) <= r * (t ** 1.4)
    return False


def icon_color(x, y):
    """Returns the RGBA color of the icon at (x, y) in 256x256 design units."""
    if not in_round_rect(x, y, 0, 0, 256, 256, 56):
        return None
    if in_flame(x, y, 128, 66, 104, 11):
        return CORE
    if in_flame(x, y, 128, 30, 88, 24):
        return AMBER
    if in_round_rect(x, y, 124, 96, 132, 126, 3):
        return WICK
    if in_round_rect(x, y, 96, 122, 160, 214, 12):
        return WAX
    if in_round_rect(x, y, 70, 204, 186, 222, 9):
        return PLATE
    return SLATE


def render_icon(size, ss=4):
    scale = 256.0 / size
    pixels = []
    for py in range(size):
        row = []
        for px in range(size):
            r = g = b = a = 0
            for sy in range(ss):
                for sx in range(ss):
                    c = icon_color((px + (sx + 0.5) / ss) * scale,
                                   (py + (sy + 0.5) / ss) * scale)
                    if c:
                        r += c[0]; g += c[1]; b += c[2]; a += 1
            n = ss * ss
            row.append((r // a, g // a, b // a, 255 * a // n) if a else (0, 0, 0, 0))
        pixels.append(row)
    return pixels


def render_check(size, ss=4):
    pts = [(0.20, 0.52), (0.42, 0.74), (0.80, 0.30)]
    thick = 0.13

    def dist_seg(px, py, a, b):
        ax, ay = a; bx, by = b
        dx, dy = bx - ax, by - ay
        t = max(0, min(1, ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy)))
        return math.hypot(px - (ax + t * dx), py - (ay + t * dy))

    pixels = []
    for py in range(size):
        row = []
        for px in range(size):
            hit = 0
            for sy in range(ss):
                for sx in range(ss):
                    x = (px + (sx + 0.5) / ss) / size
                    y = (py + (sy + 0.5) / ss) / size
                    d = min(dist_seg(x, y, pts[0], pts[1]), dist_seg(x, y, pts[1], pts[2]))
                    hit += d <= thick / 2
            row.append((255, 255, 255, 255 * hit // (ss * ss)))
        pixels.append(row)
    return pixels


# ---------------------------------------------------------------- encoders
def png_bytes(pixels):
    h, w = len(pixels), len(pixels[0])
    raw = b"".join(b"\x00" + bytes(c for p in row for c in p) for row in pixels)

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data +
                struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    return (b"\x89PNG\r\n\x1a\n" +
            chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def write_ico(path, images):
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries, blobs = b"", b""
    for size, data in images:
        dim = 0 if size >= 256 else size
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset)
        blobs += data
        offset += len(data)
    with open(path, "wb") as f:
        f.write(header + entries + blobs)


def write_tones(path, notes, length, decay, harmonics, gain, square=False, rate=44100):
    """Mixes decaying tones. notes = [(start_seconds, frequency_hz), ...]."""
    frames = bytearray()
    for i in range(int(rate * length)):
        t = i / rate
        v = 0.0
        for start, freq in notes:
            if t >= start:
                lt = t - start
                env = min(1.0, lt / 0.008) * math.exp(-lt / decay)
                for k, amp in harmonics:
                    s = math.sin(2 * math.pi * freq * k * lt)
                    v += env * amp * ((1 if s >= 0 else -1) * 0.6 if square else s)
        frames += struct.pack("<h", int(max(-1, min(1, v * gain)) * 32767))
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(frames))


def write_chime(path):
    # Soft two-note chime (E5, B5): the default Pomodoro sound.
    write_tones(path, [(0.00, 659.25), (0.16, 987.77)], 1.7, 0.45, [(1, 1.0), (2, 0.25)], 0.28)


def write_extra_sounds(folder):
    # Deep bell: one low note with inharmonic overtones and a long tail.
    write_tones(os.path.join(folder, "bell.wav"), [(0.0, 392.0)], 2.6, 0.9,
                [(1, 1.0), (2.76, 0.35), (5.4, 0.15)], 0.3)
    # Marimba: three quick rising notes with a short, woody decay.
    write_tones(os.path.join(folder, "marimba.wav"), [(0.0, 523.25), (0.14, 659.25), (0.28, 783.99)],
                1.2, 0.22, [(1, 1.0), (4, 0.2)], 0.35)
    # Digital: two short square beeps, like a classic timer.
    write_tones(os.path.join(folder, "digital.wav"), [(0.0, 1046.5), (0.25, 1046.5)], 0.6, 0.06,
                [(1, 1.0)], 0.22, square=True)
    # Kalimba: three bright plucked notes.
    write_tones(os.path.join(folder, "kalimba.wav"), [(0.0, 1046.5), (0.12, 1318.5), (0.24, 1568.0)],
                1.3, 0.35, [(1, 1.0), (3, 0.15)], 0.3)
    # Harp: a gentle rising arpeggio.
    write_tones(os.path.join(folder, "harp.wav"),
                [(0.0, 523.25), (0.09, 659.25), (0.18, 783.99), (0.27, 1046.5)],
                1.8, 0.6, [(1, 1.0), (2, 0.3)], 0.22)
    # Music box: a short tinkling melody.
    write_tones(os.path.join(folder, "musicbox.wav"),
                [(0.0, 1568.0), (0.18, 1318.5), (0.36, 1046.5), (0.54, 1174.7), (0.72, 1568.0)],
                1.9, 0.5, [(1, 1.0), (4, 0.12)], 0.22)
    # Singing bowl: one long, calm resonant tone.
    write_tones(os.path.join(folder, "bowl.wav"), [(0.0, 220.0)], 4.0, 2.5,
                [(1, 1.0), (2.71, 0.4), (5.1, 0.2)], 0.3)
    # Arcade: an 8-bit "level up".
    write_tones(os.path.join(folder, "arcade.wav"),
                [(0.0, 523.25), (0.07, 659.25), (0.14, 783.99), (0.21, 1046.5)],
                0.7, 0.08, [(1, 1.0)], 0.18, square=True)
    # Droplets: light water drops.
    write_tones(os.path.join(folder, "droplets.wav"), [(0.0, 1568.0), (0.12, 2093.0), (0.3, 1760.0)],
                0.8, 0.08, [(1, 1.0)], 0.35)
    # Doorbell: classic ding-dong.
    write_tones(os.path.join(folder, "doorbell.wav"), [(0.0, 659.25), (0.45, 523.25)], 2.0, 0.7,
                [(1, 1.0), (2, 0.2)], 0.3)
    # Soft piano: a warm C major chord.
    write_tones(os.path.join(folder, "piano.wav"), [(0.0, 261.63), (0.02, 329.63), (0.04, 392.0)],
                2.2, 0.8, [(1, 1.0), (2, 0.4), (3, 0.2)], 0.2)


if __name__ == "__main__":
    os.makedirs(ICONS, exist_ok=True)
    os.makedirs(SOUNDS, exist_ok=True)
    sizes = [16, 24, 32, 48, 64, 128, 256]
    rendered = {s: png_bytes(render_icon(s)) for s in sizes}
    write_ico(os.path.join(ICONS, "focal.ico"), [(s, rendered[s]) for s in sizes])
    with open(os.path.join(ICONS, "focal.png"), "wb") as f:
        f.write(rendered[256])
    # check.png plus @2x/@3x/@4x versions: Qt picks the one matching the
    # screen's scaling, so the check mark stays sharp on 4K monitors.
    for scale, suffix in [(1, ""), (2, "@2x"), (3, "@3x"), (4, "@4x")]:
        with open(os.path.join(ICONS, "check%s.png" % suffix), "wb") as f:
            f.write(png_bytes(render_check(14 * scale)))
    write_chime(os.path.join(SOUNDS, "chime.wav"))
    write_extra_sounds(SOUNDS)
    print("Assets written to", os.path.join(ROOT, "resources"))
