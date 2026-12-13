"""Build the Hop Peak Lines Gecko codes, one for each character.

Assembles slippi-gecko-codes/hop-peak-lines with bin/hgecko (which needs
devkitPPC and DEVKITPPC set), then writes one paste-able text file per code.
scripts/hop_peak_lines.py --write regenerates the .asm files first, when the
numbers change.

Usage: python -I scripts/build_hop_peak_lines_gecko.py
"""
from pathlib import Path
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gecko_versions  # noqa: E402
import hop_peak_lines  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
FOLDER = hop_peak_lines.FOLDER
GCT = ROOT / 'build/hop-peak-lines.gct'
LASER = "Sky blue, short dashes: a short hop's highest laser. Gray, long dashes: a full hop's. Over each floor."
TOP = "Sky blue, short dashes: the top of the character at a short hop's peak. Gray, long dashes: a full hop's."
SHADES = 'Darker over the main floor, lighter over the top platform. Fighters draw over them.'
LASER_HIGHEST = 'Light red dots on top: the highest double jump laser, from a full hop off the highest floor.'
MISSILE = ("Sky blue, short dashes: a short hop's highest super missile. Gray, long dashes: a full hop's. Over each "
           "floor.")
MISSILE_HIGHEST = ('Light red dots on top: the highest double jump super missile, from a full hop off the highest '
                   'floor.')
HIGHEST = 'Light red dots on top: the highest double jump, from a full hop off the highest floor.'
MULTI = ('Light red dots on top: each jump in the air from a full hop off the highest floor, each from the '
         "last one's peak, sparser each time.")
NOTE = 'Legal stages, while this character is in the match. Side platform lines stop at the middle. Visual only.'


def description(kind):
    """The code's `*` lines."""
    if kind in hop_peak_lines.LASERS:
        return [LASER, SHADES, LASER_HIGHEST, NOTE]
    if kind in hop_peak_lines.MISSILES:
        return [MISSILE, SHADES, MISSILE_HIGHEST, NOTE]
    return [TOP, SHADES, MULTI if kind in hop_peak_lines.MULTI else HIGHEST, NOTE]


def main():
    tool = {'win32': 'hgecko.exe', 'darwin': 'hgecko_macos_arm64'}.get(sys.platform, 'hgecko')
    GCT.parent.mkdir(exist_ok=True)
    subprocess.run([str(ROOT / 'bin' / tool), '-q', str(FOLDER), str(GCT)], check=True)
    data = GCT.read_bytes()
    assert data[:8] == bytes.fromhex('00D0C0DE00D0C0DE') and data[-8:] == bytes.fromhex('F000000000000000')
    codes = {code[3]: code for code in hop_peak_lines.CODES}
    at, built = 8, set()
    while at < len(data) - 8:
        first, count = struct.unpack_from('>II', data, at)
        assert first >> 24 == 0xC2, f'unexpected code type {first:08X}'
        address, end = 0x80000000 | (first & 0x1FFFFFF), at + 8 + count * 8
        code = codes[address]
        lines = [f'${code[0]} Hop Peak Lines (Slippi NTSC 1.02)'] + ['*' + line for line in description(code[1])]
        lines += [f'{data[i:i + 4].hex().upper()} {data[i + 4:i + 8].hex().upper()}' for i in range(at, end, 8)]
        path = hop_peak_lines.text_path(code)
        version = gecko_versions.write(path, lines)
        print(f'wrote {path.name} v{version} ({count} lines at {address:08X})')
        built.add(address)
        at = end
    assert built == set(codes), 'expected one code per character'


if __name__ == '__main__':
    main()
