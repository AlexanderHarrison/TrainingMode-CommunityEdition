"""src/peak_dashes.h's dashes, for the tests of the Hop Peak Lines that draw with them:
Target Practice's and Grabs-ercise's, and the Fox, Falco and Whole Cast Gecko codes."""
import struct

DASH, EVERY = 4.0, 6.0  # PEAK_DASH and PEAK_DASH_EVERY.


def f32(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


def dashes(left, right):
    """PeakDashes' dashes on the line from left to right, as [(start, end)], left first:
    each DASH long from a multiple of EVERY, cut to the line, in single precision."""
    left, right = f32(left), f32(right)
    k = int(f32(left / EVERY))
    if k * EVERY > left:
        k -= 1
    out, x = [], f32(k * EVERY)
    while x < right:
        s, e = max(x, left), min(f32(x + DASH), right)
        if s < e:
            out.append((s, e))
        x = f32(x + EVERY)
    return out


def dashed(lines):
    """Lines as (left, right, y, ...) to their dashes as (start, end, y, ...), in order."""
    return [(s, e, *rest) for left, right, *rest in lines for s, e in dashes(left, right)]


def vertices(lines):
    """How many GX_LINES vertices the dashes of lines (left, right, ...) take."""
    return 2 * len(dashed(lines))
