"""Build the Double Jump Height Gecko code.

Assembles slippi-gecko-codes/double-jump-height with bin/hgecko (which needs
devkitPPC and DEVKITPPC set), then writes the paste-able text file.
scripts/double_jump_height.py --write regenerates the .asm first, when the
numbers change.

Usage: python -I scripts/build_double_jump_height_gecko.py
"""
from pathlib import Path
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gecko_versions  # noqa: E402
import double_jump_height  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
FOLDER = double_jump_height.FOLDER
GCT = ROOT / 'build/double-jump-height.gct'
TEXT = 'double-jump-height.txt'
TITLE = 'Double Jump Height (Slippi NTSC 1.02)'
DESCRIPTION = ["Dotted red line where your next air jump peaks. Once you jump, it holds there in dark red until you land.",
               "Kirby and Jigglypuff: the last jump used held dark, the next one's live, sparser each jump.",
               'Whole cast; Fox and Falco: a laser at the peak, Samus a super missile. Humans only, online just you. '
               'Visual only.']


def main():
    tool = {'win32': 'hgecko.exe', 'darwin': 'hgecko_macos_arm64'}.get(sys.platform, 'hgecko')
    GCT.parent.mkdir(exist_ok=True)
    subprocess.run([str(ROOT / 'bin' / tool), '-q', str(FOLDER), str(GCT)], check=True)
    data = GCT.read_bytes()
    assert data[:8] == bytes.fromhex('00D0C0DE00D0C0DE') and data[-8:] == bytes.fromhex('F000000000000000')
    first, count = struct.unpack_from('>II', data, 8)
    assert first >> 24 == 0xC2, f'unexpected code type {first:08X}'
    address, end = 0x80000000 | (first & 0x1FFFFFF), 16 + count * 8
    assert address == double_jump_height.HOOK and end == len(data) - 8, 'expected one code at the hook'
    lines = ['$' + TITLE] + ['*' + line for line in DESCRIPTION]
    lines += [f'{data[i:i + 4].hex().upper()} {data[i + 4:i + 8].hex().upper()}' for i in range(8, end, 8)]
    version = gecko_versions.write(FOLDER / TEXT, lines)
    print(f'wrote {TEXT} v{version} ({count} lines at {address:08X})')


if __name__ == '__main__':
    main()
