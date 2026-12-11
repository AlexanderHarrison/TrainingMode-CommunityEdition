"""src/peak_dashes.h's dashes, for the tests of the lines that draw with them: the Hop Peak
Lines (Target Practice's and Grabs-ercise's, and the Hop Peak Lines and Whole Cast Gecko codes)
and Double Jump Height's dots (the events' and the Gecko code's)."""
import struct

# (dash, every) of PeakShortHop, PeakFullHop and PeakDots' first, and (dash, every, group,
# apart) of PeakDots' grouped ones: Kirby's and Jigglypuff's second to fifth jumps in the air.
SHORT_HOP = (3.0, 5.0)  # PEAK_SH_DASH, PEAK_SH_EVERY
FULL_HOP = (6.0, 12.0)  # PEAK_FH_DASH, PEAK_FH_EVERY
DOTS = (0.5, 1.5)  # PEAK_DOT, PEAK_DOT_EVERY
JUMP_DOTS = (DOTS, (0.5, 6.0, 2, 1.5), (0.5, 10.0, 3, 1.5), (0.5, 15.0, 4, 1.5), (0.5, 20.0, 5, 1.5))
HOPS = (SHORT_HOP, FULL_HOP)


def f32(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


def dashes(left, right, pattern):
    """PeakDashes' dashes on the line from left to right, as [(start, end)], left first:
    each the pattern's dash long from a multiple of its every (a group of them, apart, if the
    pattern has one), cut to the line, in single precision."""
    dash, every, group, apart = (*pattern, 1, 0.0)[:4]
    left, right = f32(left), f32(right)
    k = int(f32(left / every))
    if k * every > left:
        k -= 1
    out, x = [], f32(k * every)
    while x < right:
        for i in range(group):
            d = f32(x + f32(i * apart))
            s, e = max(d, left), min(f32(d + dash), right)
            if s < e:
                out.append((s, e))
        x = f32(x + every)
    return out


def dashed(lines, patterns=HOPS):
    """Lines as (left, right, y, ...) to their dashes as (start, end, y, ...), in order, line
    i in patterns[i % len(patterns)]: by default the hops' lines, short hop then full hop."""
    return [(s, e, *rest) for i, (left, right, *rest) in enumerate(lines)
            for s, e in dashes(left, right, patterns[i % len(patterns)])]


def vertices(lines, patterns=HOPS):
    """How many GX_LINES vertices the dashes of lines (left, right, ...) take, as dashed."""
    return 2 * len(dashed(lines, patterns))
