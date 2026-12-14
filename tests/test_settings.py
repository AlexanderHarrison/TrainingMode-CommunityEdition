"""Run the actual freestanding PowerPC settings codec/service and hook macros.

Build tests/settings-test.elf into build first (see DEVELOPMENT.md).
Requires Unicorn, installed into build/test-deps or the Python environment.
"""
from pathlib import Path
import random
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/test-deps"))
from unicorn import Uc, UcError, UC_ARCH_PPC, UC_MODE_32, UC_MODE_BIG_ENDIAN
from unicorn import ppc_const as reg

RECORD = 0x8045A6C0 + 0x1F24
STOP = 0x100000
IDS = [0, 1, 3, 5, 8, 9, 10, 12, 13, 14, 16, 18, 19, 20, 21, 22, 24, 26, 28]
# Global Settings pages, read down the left column then the right; 255 = gap.
EDITOR = [
    [0,1,20,19,5,8,30,255,3,16,27,18,28,255,255, 9,10,24,12,255,21,22,255,26,13,14,255,29,6],
    # The left column has the character overlays: Hitbox Trails Very Fast (2)
    # and Instant (4), Hitbox Trails See-Thru (39) and Behind (40), the flashes,
    # Invincibility Overlay (25) and Stoplight (36), Threat Lines (Opps) (41) and
    # (You) (42), Hop Peak Lines (You) (50) and Up-B Overlay (You) (51), then with
    # no gap left Infinite Shields (23) and Full Charge B Moves (49). The right column, after the
    # column break, has the stage overlays (Blast Zones 35, Randall Overlay 31
    # and Randall Timer Minimap 38), then after gaps Don't Reset Timers (34),
    # development builds' Disable Dev Debug Menu (37), and in the bottom-right
    # corner the line colors' legend (43..48: Double Jump, Full Hop, Short Hop,
    # Dash, Wavedash and Drop-Through Lines); the settings ELF is built with
    # TM_DEBUG.
    [2,4,39,40,7,17,11,25,36,41,42,50,51,23,49, 35,31,38,255,34,255,37,255,43,44,45,46,47,48],
    # Fixed Grid OSD Positions: page one's OSD rows, then JC Shine (32) and Reset All (33).
    [0,1,20,19,5,8,30,255,3,16,27,18,28,255,255, 9,10,24,12,255,21,22,255,26,13,14,255,32,33],
]
GRID_CELL = 37  # TM_SETTING_OSD_GRID_CELL: index OSD slot (21 = JC Shine), 0 Auto, 1..30.
SLOT = {id: slot for slot, id in enumerate(IDS + [30, 27])}
JC_SLOT = 21
def signed(value): return value - (1 << 32) if value >= 1 << 31 else value
PHYSICAL = [0,1,2,3,4,5,6,7,8,9,11,10,24,26,28,12,13,14,15,16,17,18,19,20,21,22,23,25,27]
EDITOR_PAGE = 35
TRANSLUCENT_MODE = 0x100  # TM_TRAIL_TRANSLUCENT, OR'd into a trail mode.
# TM_FLAG_TRAILS_*: Very Fast, Instant and Translucent, whose rows are native
# rows TRAIL_ROWS, and the retired Translucent Very Fast and Instant flags.
VF, INSTANT, TRANSLUCENT, RETIRED_TRAILS = 1, 2, 15, (16, 17)
TRAIL_FLAGS, TRAIL_ROWS = (VF, INSTANT, TRANSLUCENT), (2, 4, 39)
CARD = 0x8045A6C0
MENU_A, MENU_B, MENU_L, MENU_R = 0x200, 0x20, 0x40, 0x80
def editor_row(id):
    for page, rows in enumerate(EDITOR):
        if id in rows: return page, rows.index(id)
def open_editor(m, page=0):
    m.call("TestEditorInit")
    if page:
        m.call("TestEditorInput", MENU_L, 0)  # The press that opened the menu is ignored.
        # R goes forward and L back, so the last page is one L away.
        m.call("TestEditorInput", MENU_R if page == 1 else MENU_L, 0)
        m.call("TestEditorReload")


def gpr(n):
    return getattr(reg, f"UC_PPC_REG_{n}")


def styled_ascii(m, line):
    raw=bytes(m.call("TestStyleStringChar",line,i) for i in range(112)).split(b"\0",1)[0]
    result=[]; color=None; i=0
    while i < len(raw):
        if raw[i] == 0x1B:
            color=int(raw[i+1:i+9],16);i+=9
        else: result.append((chr(raw[i]),color));i+=1
    return "".join(c for c,_ in result),result,raw


class Machine:
    def __init__(self):
        self.cpu = Uc(UC_ARCH_PPC, UC_MODE_32 | UC_MODE_BIG_ENDIAN)
        self.cpu.mem_map(0x100000, 0x100000)
        self.cpu.mem_map(0x80000000, 0x500000)
        # Verified against the local native DOL, function 0x800C0658.
        self.cpu.mem_write(0x800C0658, bytes.fromhex("800304302c0000004182000c386304084e800020386304884e800020"))
        dol = (ROOT / "build/Start.dol").read_bytes()
        for address, size in [(0x8040C680,574),(0x8040C8C0,574),(0x8040CB00,640),
                              (0x803A67EC,0x3AC),(0x803A6B98,0x1F24),
                              (0x8040C568,0xAC),(0x804DE000,0xC00)]:
            for section in range(18):
                offset, base, length = [struct.unpack_from(">I",dol,at+section*4)[0] for at in (0,0x48,0x90)]
                if base <= address and address + size <= base + length:
                    self.cpu.mem_write(address,dol[offset+address-base:offset+address-base+size])
                    break
            else: raise AssertionError("Native font tables missing from input DOL")
        self.cpu.reg_write(reg.UC_PPC_REG_MSR, 1 << 13)  # Enable FPR saves in native hooks.
        elf = (ROOT / "build/settings-test.elf").read_bytes()
        shoff = struct.unpack_from(">I", elf, 0x20)[0]
        shsize, shnum = struct.unpack_from(">HH", elf, 0x2E)
        sections = [struct.unpack_from(">10I", elf, shoff + i * shsize) for i in range(shnum)]
        self.symbols = {}
        for s in sections:
            _, kind, flags, address, offset, size, link, _, _, entsize = s
            if flags & 2 and size and kind != 8:
                self.cpu.mem_write(address, elf[offset:offset + size])
            if kind == 2:
                strings = sections[link]
                table = elf[strings[4]:strings[4] + strings[5]]
                for i in range(0, size, entsize):
                    name, value, _, _, _, _ = struct.unpack_from(">IIIBBH", elf, offset + i)
                    text = table[name:].split(b"\0", 1)[0].decode()
                    self.symbols[text] = value
        self.cpu.reg_write(gpr(1), 0x80400000)
        self.cpu.reg_write(gpr(2), 0x80300000)
        # Function slots appended after the original 27 exports.
        for slot, name in [(27, "Settings_Get"), (28, "Settings_Set")]:
            self.cpu.mem_write(0x80300000 - 200 + slot * 4, struct.pack(">I", self.symbols[name]))
        # The shared observer fans out to the inactive Under Fire fixture.
        self.cpu.mem_write(0x80407D00, struct.pack('>I', 0x4E800020))
        self.cpu.mem_write(0x80300000 - 200 + 49 * 4, struct.pack('>I', self.symbols['EventTiming_Observe']))
        self.cpu.mem_write(0x80000000, b"TMTE01")
        self.cpu.mem_write(RECORD - 8, b"\xA5" * 60)

    def install_hook(self, address, allocation=0x80480000):
        data = (ROOT / "build/settings-codes-test.gct").read_bytes()
        needle = struct.pack(">I", 0xC2000000 | (address & 0x01FFFFFF))
        offset = data.find(needle)
        if offset < 0: raise AssertionError(f"Native C2 hook missing at {address:x}")
        lines = struct.unpack_from(">I",data,offset+4)[0]
        body = bytearray(data[offset+8:offset+8+lines*8])
        assert len(body) == lines*8
        struct.pack_into(">I",body,len(body)-4,0x48000000|((address+4-allocation-len(body)+4)&0x03FFFFFC))
        self.cpu.mem_write(allocation,bytes(body))
        self.cpu.mem_write(address,struct.pack(">I",0x48000000|((allocation-address)&0x03FFFFFC)))
        return allocation

    def native_text(self, value):
        self.install_hook(0x803A684C)
        source,output=0x80403000,0x80403200
        self.cpu.mem_write(source,value+b"\0")
        self.cpu.mem_write(output-8,b"\xA5"*8+b"\0"*160+b"\xA5"*8)
        self.symbols["NativeTextConvert"] = 0x803A67EC
        size=self.call("NativeTextConvert",output,source)
        assert size <= 160
        assert bytes(self.cpu.mem_read(output-8,8)) == b"\xA5"*8
        assert bytes(self.cpu.mem_read(output+160,8)) == b"\xA5"*8
        return bytes(self.cpu.mem_read(output,size))

    def native_width(self, encoded):
        """Execute the native parser at the PC shown in the user's warning."""
        self.install_hook(0x803A824C,0x80482000)
        stream,text,output,sis=0x80403400,0x80403600,0x80403800,0x80403A00
        self.cpu.mem_write(stream,encoded+b"\0")
        self.cpu.mem_write(text,bytes(0xA4))
        self.cpu.mem_write(text+0x68,struct.pack(">IHH",0x80403C00,0,64))
        self.cpu.mem_write(0x80403C00,bytes(64))
        self.cpu.mem_write(text+0x78,struct.pack(">3f",0,1,1))
        self.cpu.mem_write(text+0x9D,b"\x01")  # Native glyph kerning enabled.
        self.cpu.mem_write(0x804D1124,struct.pack(">I",sis))
        # Built-in 0x20xx glyphs use the menu table; ordinary 0x40xx ASCII
        # uses bounded custom-SIS kerning. The old stray 0xFF glyph indexes
        # beyond that mapped table, reproducing the pointer warning.
        self.cpu.mem_write(sis,struct.pack(">2I",0,0x001FF800))
        self.cpu.mem_write(0x001FF800,b"\x04\x08"*256)
        self.symbols["NativeWidth"] = 0x803A8134
        saved_r2=self.cpu.reg_read(gpr(2))
        self.cpu.reg_write(gpr(2),0x804DF9E0)
        self.cpu.reg_write(gpr(1),0x80400000)
        try: self.call("NativeWidth",stream,text,output,output+4)
        finally: self.cpu.reg_write(gpr(2),saved_r2)
        return struct.unpack(">2f",self.cpu.mem_read(output,8))

    def native_subtexts(self, rows):
        """Use the same native locator used by SetText/Position/Scale/Color."""
        stream=0x80404400
        chunks=[b"\x07"+struct.pack(">2h",0,i*30)+b"\x0c\xff\xff\xff\x0e\x01\0\x01\0"+
                row+b"\x0f\x0d" for i,row in enumerate(rows)]
        self.cpu.mem_write(stream,b"".join(chunks)+b"\0")
        self.symbols["NativeSubtext"] = 0x803A6FEC
        expected=stream
        for i,chunk in enumerate(chunks):
            found=self.call("NativeSubtext",stream,i,0)
            if found != expected: raise AssertionError(f"Row {i} corrupted: {found:x} != {expected:x}")
            expected+=len(chunk)
        return chunks

    def native_rewrite_rows(self, sources, updates, patch_iterator=True):
        """Use real SetText/Position/Scale/Color on one complete text buffer."""
        if patch_iterator: self.install_hook(0x803A7068,0x80481000)
        rows=[self.native_text(source) for source in sources]
        self.native_subtexts(rows)
        stream,text,pool=0x80410000,0x80404000,0x80404300
        chunks=[b"\x07"+struct.pack(">2h",0,i*30)+b"\x0c\xff\xff\xff\x0e\x01\0\x01\0"+
                row+b"\x0f\x0d" for i,row in enumerate(rows)]
        initial=b"".join(chunks)
        self.cpu.mem_write(stream-8,b"\xA5"*8+b"\0"*4096+b"\xA5"*8)
        self.cpu.mem_write(stream,initial+b"\0")
        self.cpu.mem_write(text,bytes(0xA4))
        self.cpu.mem_write(text+0x5C,struct.pack(">3I",stream,stream+len(initial)-2,pool))
        self.cpu.mem_write(pool,struct.pack(">4I",stream+len(initial),stream,4096,len(rows)))
        address=self.symbols["TestTextCopyFormat"]
        self.cpu.mem_write(0x80323DC8,struct.pack(">4I",0x3D800000|(address>>16),
            0x618C0000|(address&65535),0x7D8903A6,0x4E800420))
        self.symbols.update(NativeSetText=0x803A70A0,NativePosition=0x803A746C,
                            NativeScale=0x803A7548,NativeColor=0x803A74F0,NativeSubtext=0x803A6FEC)
        saved_r2=self.cpu.reg_read(gpr(2))
        try:
            self.cpu.reg_write(gpr(2),0x804DF9E0)
            for index,source in updates:
                expected=self.native_text(source);rows[index]=expected
                self.cpu.mem_write(0x80403000,source+b"\0")
                self.call("NativeSetText",text,index,0x80403000)
                for function,x,y in [("NativePosition",0.0,index*30.0),("NativeScale",1.0,1.0)]:
                    self.cpu.reg_write(reg.UC_PPC_REG_FPR1,struct.unpack(">Q",struct.pack(">d",x))[0])
                    self.cpu.reg_write(reg.UC_PPC_REG_FPR2,struct.unpack(">Q",struct.pack(">d",y))[0])
                    self.call(function,text,index)
                self.cpu.mem_write(0x80403E00,b"\xff\xff\xff\xff")
                self.call("NativeColor",text,0,0x80403E00)
                current=struct.unpack(">I",self.cpu.mem_read(pool,4))[0]
                self.assert_stream_rows(stream,current,rows)
                assert bytes(self.cpu.mem_read(stream-8,8)) == b"\xA5"*8
                assert bytes(self.cpu.mem_read(stream+4096,8)) == b"\xA5"*8
        finally: self.cpu.reg_write(gpr(2),saved_r2)
        return rows

    def assert_stream_rows(self, stream, current, rows):
        for index,expected in enumerate(rows):
            group=self.call("NativeSubtext",stream,index,0)
            if not group: raise AssertionError(f"Missing native row {index}")
            body=group+14
            actual=bytes(self.cpu.mem_read(body,len(expected)+2))
            if actual != expected+b"\x0f\x0d":
                raise AssertionError(f"Row {index} retained/corrupted text: {actual.hex()}")
            self.native_width(expected)
        last=self.call("NativeSubtext",stream,len(rows)-1,0)
        if last+14+len(rows[-1])+2 != current:
            raise AssertionError("Native buffer end/row boundaries changed incorrectly")

    def call(self, name, *args):
        for i, value in enumerate(args, 3):
            self.cpu.reg_write(gpr(i), value & 0xFFFFFFFF)
        self.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
        self.cpu.emu_start(self.symbols[name], STOP, count=400000)
        if self.cpu.reg_read(reg.UC_PPC_REG_PC) != STOP:
            raise AssertionError(f"{name} did not return")
        return self.cpu.reg_read(gpr(3))

    def record(self):
        return bytes(self.cpu.mem_read(RECORD, 44))

    def put(self, data):
        assert len(data) == 44
        self.cpu.mem_write(RECORD, bytes(data))

    def init(self):
        self.call("TMSettings_Init", RECORD)

    def read(self, field, index=0):
        return self.call("TMSettings_Read", RECORD, field, index)

    def write(self, field, index, value):
        return self.call("TMSettings_Write", RECORD, field, index, value)


class RelocatedDATSettingsTests(unittest.TestCase):
    """Exercise hmex's emitted DAT with the native MEX relocation rules.

    The original ELF tests cannot catch relocation-table addend loss. Requires
    build/settings-relocated-test.dat from the runner; the input is never modified.
    """
    dat_path = ROOT / "build/settings-relocated-test.dat"

    def setUp(self):
        self.m = Machine()
        self.m.cpu.mem_map(0x80500000, 0x1300000)
        dat = self.dat_path.read_bytes()
        _, data_size, reloc_count, root_count, ref_count = struct.unpack_from(">5I", dat)
        nodes = 32 + data_size + reloc_count * 4
        strings = nodes + (root_count + ref_count) * 8
        header = None
        for i in range(root_count):
            offset, name = struct.unpack_from(">II", dat, nodes + i * 8)
            if dat[strings + name:].split(b"\0", 1)[0] == getattr(self, 'dat_root', b'tmFunction'):
                header = struct.unpack_from(">6I", dat, 32 + offset)
        self.assertIsNotNone(header)
        code, table, count, exports, num_exports, size = header
        self.base = 0x80700000
        payload = bytearray(dat[32 + code:32 + code + size])
        for i in range(count):
            word, target = struct.unpack_from(">II", dat, 32 + table + i * 8)
            kind, offset = word >> 24, word & 0xFFFFFF
            # Native loader treats 0x8... targets as absolute, others as offsets.
            if target & 0xF0000000 != 0x80000000:
                target = (target + self.base) & 0xFFFFFFFF
            if kind == 1:
                struct.pack_into(">I", payload, offset, target)
            elif kind == 4:
                struct.pack_into(">H", payload, offset, target & 0xFFFF)
            elif kind == 6:
                struct.pack_into(">H", payload, offset, ((target + 0x8000) >> 16) & 0xFFFF)
            elif kind == 10:
                old = struct.unpack_from(">I", payload, offset)[0]
                branch = (target - self.base - offset) & 0x03FFFFFC
                struct.pack_into(">I", payload, offset, old | branch)
            elif kind == 26:
                struct.pack_into(">I", payload, offset, (target - self.base - offset) & 0xFFFFFFFF)
            else:
                self.fail(f"Unknown native MEX relocation {kind}")
        self.m.cpu.mem_write(self.base, bytes(payload))
        for i in range(num_exports):
            index, offset = struct.unpack_from(">II", dat, 32 + exports + i * 8)
            if getattr(self, 'dat_root', b'tmFunction') == b'evFunction':
                if index == 2: self.m.symbols['DAT_SweetspotThink'] = self.base + offset
                continue
            if index in [27, 28, 38, 39, 40, 41, 46, 47, 48, 49]:
                self.m.symbols[{27:"DAT_Get",28:"DAT_Set",38:"DAT_Commit",39:"DAT_Characters",
                               40:"DAT_UnderFire",41:"DAT_UnderFireScore",
                               46:"DAT_UnderFireControl",47:"DAT_UnderFireRegrab",48:"DAT_UnderFireCamera",49:"DAT_UnderFireTiming"}[index]] = self.base + offset
        # Native memcpy is an external SDK dependency; use the tested PPC stub.
        address = self.m.symbols["memcpy"]
        self.m.cpu.mem_write(0x800031F4, struct.pack(">4I", 0x3D800000 | (address >> 16),
            0x618C0000 | (address & 0xFFFF), 0x7D8903A6, 0x4E800420))
        link = (ROOT / "MexTK/melee.link").read_text()
        native_memset = int(next(line.split(":")[0] for line in link.splitlines() if line.endswith(":memset")), 16)
        address = self.m.symbols["memset"]
        self.m.cpu.mem_write(native_memset, struct.pack(">4I", 0x3D800000 | (address >> 16),
            0x618C0000 | (address & 0xFFFF), 0x7D8903A6, 0x4E800420))

    def test_under_fire_menu_default_and_explicit_exit_after_real_dat_relocation(self):
        from unicorn import UC_HOOK_CODE
        m = self.m
        m.init()
        before = m.record()
        m.call('DAT_Set',29,1,1)  # This test starts with an existing count record.
        m.call('DAT_Set',29,2,1)  # And a saved Lava Overlay choice.
        before = m.record()
        m.cpu.mem_write(0x8045A6C0 + 0x535, b'\x02')  # Capture Under Fire's event ID.
        start = m.symbols['DAT_UnderFire']
        # The first direct call creates the C menu. Bound rendering/allocation,
        # while executing the real relocated initialization and Exit callback.
        for pc in range(start, start + 1024, 4):
            word = struct.unpack('>I', m.cpu.mem_read(pc, 4))[0]
            if word & 0xFC000003 == 0x48000001:
                delta = word & 0x03FFFFFC
                if delta & 0x02000000: delta -= 0x04000000
                create_menu = pc + delta
                break
        else: self.fail('Under Fire does not create its event menu')
        menus, ended, text_rows, scores, played, saves = [], [], [], [], [], []
        saved_score = [90]
        rows = [0]
        def dependencies(cpu, address, size, user):
            if address == create_menu:
                menus.append(cpu.reg_read(gpr(3)))
                cpu.reg_write(gpr(3), 0x80407600)
            elif address == 0x8003418C: cpu.reg_write(gpr(3), 0)  # No fighters during menu init.
            elif address == 0x8016C7F0: ended.append(True)
            elif address == 0x8001CC84: saves.append(saved_score[0])
            elif address == 0x8015CF5C: cpu.reg_write(gpr(3), saved_score[0])
            elif address == 0x8015CF70:
                scores.append((cpu.reg_read(gpr(3)), cpu.reg_read(gpr(4))))
                saved_score[0] = cpu.reg_read(gpr(4))
            elif address == 0x8015CEB4: played.append(cpu.reg_read(gpr(3)))
            elif address == 0x803A611C: cpu.reg_write(gpr(3), 7)
            elif address == 0x803901F0: cpu.reg_write(gpr(3), 0)  # No Lava Overlay GOBJ outside a match.
            elif address == 0x803A6754:
                cpu.reg_write(gpr(3), 0x80407A00)
                rows[0] = 0
            elif address == 0x803A6B98:
                cpu.reg_write(gpr(3), rows[0])
                rows[0] += 1
            elif address == 0x803A70A0:
                text_rows.append(tuple(cpu.reg_read(gpr(n)) for n in (4, 6, 7, 8)))
            elif address not in (0x803A74F0,0x803A7548): return
            cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))
        hook = m.cpu.hook_add(UC_HOOK_CODE, dependencies)
        try:
            m.call('DAT_UnderFire')
            self.assertEqual(len(menus), 1)
            menu = menus[0]
            self.assertEqual(bytes(m.cpu.mem_read(menu + 4, 3)), b'\x09\0\0')
            options = struct.unpack('>I', m.cpu.mem_read(menu + 8, 4))[0]
            label = struct.unpack('>I', m.cpu.mem_read(options + 12, 4))[0]
            self.assertEqual(bytes(m.cpu.mem_read(label, 32)), b'Highlight Dropped Invincibility\0')
            self.assertEqual(bytes(m.cpu.mem_read(options + 6, 4)), b'\0\1\0\1')
            trail_row=options+44
            trail_label=struct.unpack('>I',m.cpu.mem_read(trail_row+12,4))[0]
            self.assertEqual(bytes(m.cpu.mem_read(trail_label,14)),b'Hitbox Trails\0')
            self.assertEqual(bytes(m.cpu.mem_read(trail_row+6,4)),bytes(4))
            lava_row=options+4*44
            lava_label=struct.unpack('>I',m.cpu.mem_read(lava_row+12,4))[0]
            self.assertEqual(bytes(m.cpu.mem_read(lava_label,13)),b'Lava Overlay\0')
            self.assertEqual(bytes(m.cpu.mem_read(lava_row+6,4)),b'\0\1\0\1')  # Saved choice loads.
            self.assertNotEqual(bytes(m.cpu.mem_read(0x80479D88, 4)), bytes(4))  # Menu update installed.
            self.assertEqual(ended, [])
            self.assertEqual(scores, [])  # Best attempts are kept in RAM until Exit.
            self.assertEqual(text_rows[-6][:2], (4, 0))
            self.assertEqual(text_rows[-1][:2], (9, 0))
            self.assertEqual(m.record(), before)
            m.cpu.mem_write(options + 6, b'\0\0')
            m.cpu.mem_write(trail_row+6,b'\0\3')
            m.call('DAT_UnderFire')
            self.assertEqual(bytes(m.cpu.mem_read(options + 6, 2)), b'\0\1')  # New event defaults On.
            self.assertEqual(bytes(m.cpu.mem_read(trail_row+6,4)),bytes(4))  # Trails default Off on reentry.
            for _ in range(120):m.call('DAT_UnderFireScore',1)
            m.call('DAT_UnderFireScore',0)
            self.assertEqual(text_rows[-6][:2], (4, 120))
            self.assertEqual(text_rows[-1][:2], (9, 120))
            self.assertEqual(scores, [])
            m.call('DAT_UnderFireControl',0,1)  # A later, shorter attempt cannot erase the best.
            for _ in range(3):m.call('DAT_UnderFireScore',1)
            self.assertEqual(text_rows[-6][:2],(4,3))
            self.assertEqual(text_rows[-1][:2],(9,120))
            m.symbols['DAT_UnderFireExit'] = struct.unpack('>I', m.cpu.mem_read(options + 8 * 44 + 40, 4))[0]
            m.call('DAT_UnderFireExit', 0x80407600)
            self.assertEqual(ended, [True])
            self.assertEqual(scores, [(2, 120)])
            self.assertEqual(played, [2])
            self.assertEqual(saves, [120])  # The score is stored before native card saving.
            self.assertEqual(bytes(m.cpu.mem_read(0x8046B6A0, 1)), b'\x03')
            self.assertEqual(m.record(), before)
            for score in (0, 80, 120):
                m.call('DAT_UnderFire')
                self.assertEqual(text_rows[-6][:2], (4, 0))
                self.assertEqual(text_rows[-1][:2], (9, 0))
                for _ in range(score):m.call('DAT_UnderFireScore',1)
                m.call('DAT_UnderFireExit', 0x80407600)
            self.assertEqual(scores, [(2, 120)])  # Empty, lower and tied sessions never lower the record.
            m.call('DAT_UnderFire')
            for _ in range(121):m.call('DAT_UnderFireScore',1)
            self.assertEqual(text_rows[-6][:2], (4, 121))
            self.assertEqual(text_rows[-1][:2], (9, 121))
            m.call('DAT_UnderFireExit', 0x80407600)
            self.assertEqual(scores[-1], (2, 121))
            self.assertEqual(m.record(), before)
        finally: m.cpu.hook_del(hook)

    def test_character_export_after_real_dat_relocation_and_event_switch(self):
        m=self.m;m.init();backup=0x8045A6C0+3344
        m.cpu.mem_write(0x8045A6C0+0x535,b'\0') # General Tech / Lab.
        m.cpu.mem_write(backup+104,b'\x14');m.cpu.mem_write(backup+140,b'\x09')
        m.call('DAT_Characters',1)
        self.assertEqual((m.call('DAT_Get',24,0),m.call('DAT_Get',24,1)),(20,9))
        m.cpu.mem_write(backup+104,b'\x21');m.cpu.mem_write(backup+140,b'\x21')
        m.call('DAT_Characters',0)
        self.assertEqual(bytes(m.cpu.mem_read(backup+104,1)),b'\x14')
        self.assertEqual(bytes(m.cpu.mem_read(backup+140,1)),b'\x09')
        # Ledgedash has no selectable CPU; its incidental backup must not stick.
        m.cpu.mem_write(0x8045A6C0+0x535,b'\x02');m.cpu.mem_write(backup+140,b'\x0C')
        m.call('DAT_Characters',1)
        self.assertEqual(m.call('DAT_Get',24,1),9)
        m.cpu.mem_write(0x8045A6C0+0x535,b'\xFF')
        before=m.record();m.call('DAT_Characters',1);self.assertEqual(m.record(),before)

    def test_new_save_identity_and_repeated_reads_after_real_dat_relocation(self):
        m = self.m
        blank = bytearray(44)
        blank[4:6] = b"\1\1"
        m.put(blank)
        self.assertEqual(m.call("DAT_Get", 1, 0), 1)
        self.assertEqual(m.record()[38:40], b"TY")
        self.assertEqual(m.record()[10] >> 6, 3)
        for _ in range(10):
            self.assertEqual(m.call("DAT_Get", 1, 0), 1)
        m.call("DAT_Set", 11, 7, 1)
        self.assertEqual(m.call("DAT_Get", 11, 7), 1)
        m.call("DAT_Set", EDITOR_PAGE, 0, 1)  # Global Overlays & Gameplay.
        m.call("DAT_Set", 17, 0, 1)  # Very Fast row; native physical ID 0.
        self.assertEqual(m.call("DAT_Get", 11, 1), 1)
        self.assertEqual(m.call("DAT_Get", 17, 0), 1)
        m.call("DAT_Set", EDITOR_PAGE, 0, 0)
        before = m.record()
        m.call("DAT_Set", 17, 6, 1)  # A-Smash palette uses the separate extension.
        self.assertEqual(m.record(), before)

    def test_relocated_dat_migration_and_foreign_identity_preserve_records(self):
        m = self.m
        m.init()
        old = bytearray(m.record())
        old[10] = 0xBF
        m.put(old)
        self.assertEqual(m.call("DAT_Get", 11, 7), 0)
        self.assertEqual(m.record()[10] >> 6, 3)
        before = m.record()
        m.cpu.mem_write(0x80000000, b"GTME01")
        m.call("DAT_Set", 11, 7, 1)
        self.assertEqual(m.record(), before)

    def test_event_preferences_through_real_dat_relocation_and_reload(self):
        m = self.m
        m.init()
        m.call("DAT_Set", 11, 8, 1)
        m.call("DAT_Set", 18, 4, 0)  # Hints Off.
        m.call("DAT_Set", 18, 0, 4)
        m.call("DAT_Set", 19, 0, 199)
        m.call("DAT_Set", 19, 4, 1)  # Infinite mode On.
        saved = m.record()
        fresh = Machine()
        fresh.put(saved)
        for _ in range(10):
            self.assertEqual(m.call("DAT_Get", 18, 4), 0)
            self.assertEqual(m.call("DAT_Get", 19, 4), 1)
            self.assertEqual(fresh.call("Settings_Get", 18, 0), 4)
            self.assertEqual(fresh.call("Settings_Get", 19, 0), 199)
            self.assertEqual(fresh.call("Settings_Get", 19, 4), 1)
            self.assertEqual(fresh.call("Settings_Get", 11, 8), 1)
        self.assertEqual(fresh.record(), saved)
        self.assertEqual(fresh.call("TestDirty"), 0)

    def test_sweetspot_guides_through_real_dat_relocation_and_reload(self):
        m = self.m; m.init()
        self.assertEqual(m.call("DAT_Get", 25, 0), 1)
        before = m.record()
        m.call("DAT_Set", 25, 0, 0)
        expected = bytearray(before); expected[40] |= 0x80
        self.assertEqual(m.record(), bytes(expected))
        fresh = Machine(); fresh.put(m.record())
        self.assertEqual(fresh.call("Settings_Get", 25, 0), 0)
        self.assertEqual(fresh.call("TestDirty"), 0)
        m.call("DAT_Set", 25, 0, 1)
        self.assertEqual(m.record(), before)

    def test_sweetspot_camera_through_real_dat_relocation_and_reload(self):
        m = self.m; m.init()
        self.assertEqual(m.call('DAT_Get', 32, 0), 0)
        before = m.record()
        m.call('DAT_Set', 32, 0, 1)
        expected = bytearray(before); expected[43] |= 0x80
        self.assertEqual(m.record(), bytes(expected))
        fresh = Machine(); fresh.put(m.record())
        self.assertEqual(fresh.call('Settings_Get', 32, 0), 1)
        self.assertEqual(fresh.call('TestDirty'), 0)
        m.call('DAT_Set', 32, 0, 0)
        self.assertEqual(m.record(), before)

    def test_layout_and_runtime_page_use_relocated_accessors_without_touching_preferences(self):
        m = self.m; m.init()
        m.call("DAT_Set",19,4,1); m.call("DAT_Set",18,4,0)
        before = m.record()
        for choice in range(6):
            m.call("DAT_Set",22,0,choice)
            self.assertEqual(m.call("DAT_Get",22,0),choice)
            self.assertEqual(m.call("DAT_Get",19,4),1)
            self.assertEqual(m.call("DAT_Get",18,4),0)
        saved=m.record()
        m.call("DAT_Set",23,0,4)
        self.assertEqual(m.call("DAT_Get",23,0),4)
        self.assertEqual(m.record(),saved)
        self.assertEqual(m.record()[40:43],before[40:43])

    def test_relocated_pending_save_survives_native_dirty_reset(self):
        m=self.m;m.init();m.call('DAT_Set',18,4,0);m.call('DAT_Set',19,4,1)
        self.assertEqual(m.call('TestDirty'),0)
        m.call('DAT_Commit');self.assertEqual(m.call('TestDirty'),0)
        m.cpu.mem_write(0x80433318,bytes(0x68))
        m.cpu.mem_write(0x80433330,struct.pack('>I',1))
        m.cpu.mem_write(0x80433374,struct.pack('>I',0x80407000))
        m.cpu.mem_write(0x80432A68,struct.pack('>2I',0x80409000,0x8040A000))
        m.call('DAT_Commit');self.assertEqual(m.call('TestDirty'),1)
        self.assertEqual(m.call('DAT_Get',18,4),0);self.assertEqual(m.call('DAT_Get',19,4),1)


class NativeCardSaveTests(unittest.TestCase):
    STATE=0x80433318
    WORK=0x80432A68
    ICONS=0x80407000

    def setUp(self):
        self.m=Machine();self.m.init()
        self.m.cpu.mem_write(self.STATE,bytes(0x68))
        self.m.cpu.mem_write(self.WORK,bytes(8))
        dol=(ROOT/'build/Start.dol').read_bytes()
        start,size=0x8001C600,0x800
        for section in range(18):
            offset,base,length=[struct.unpack_from('>I',dol,at+section*4)[0] for at in (0,0x48,0x90)]
            if base<=start and start+size<=base+length:
                self.m.cpu.mem_write(start,dol[offset+start-base:offset+start-base+size]);break
        else:self.fail('Native card routines missing')
        self.m.symbols['NativeSave']=0x8001CC84
        self.m.symbols['NativeSaveWait']=0x8001CDB4
        self.leaf(0x80304470,0);self.leaf(0x80164ABC,1)
        self.leaf(0x8001C658,0x80408000) # Date/banner string, not part of the null-table failure.
        self.leaf(0x8001BE30,11) # Successful asynchronous request, no real card is written.
        self.leaf(0x8001B6F8,0)
        self.m.cpu.mem_write(self.ICONS,struct.pack('>4I',*[0x80408000]*4))

    def leaf(self,address,value):
        self.m.cpu.mem_write(address,struct.pack('>3I',0x3C600000|(value>>16),0x60630000|(value&65535),0x4E800020))

    def ready(self,enable=1,icons=ICONS,work=0x80409000,buffer=0x8040A000,card_state=0):
        m=self.m
        m.cpu.mem_write(self.STATE+0x18,struct.pack('>I',enable))
        m.cpu.mem_write(self.STATE+0x5C,struct.pack('>I',icons))
        m.cpu.mem_write(self.STATE+8,struct.pack('>I',card_state))
        m.cpu.mem_write(self.WORK,struct.pack('>2I',work,buffer))

    def test_unpatched_save_reproduces_the_reported_pc_and_null_read(self):
        m=self.m;m.cpu.mem_write(self.STATE+0xC,struct.pack('>I',1))
        with self.assertRaises(UcError):m.call('NativeSave')
        self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_PC),0x8001C868)
        self.assertEqual(m.cpu.reg_read(gpr(3))+m.cpu.reg_read(gpr(0)),4)

    def test_native_poll_and_wait_defer_each_uninitialized_resource_without_losing_dirty(self):
        m=self.m;m.install_hook(0x8001CC84,0x80481000);m.install_hook(0x8001CDB4,0x80482000)
        for missing in ['enable','icons','work','buffer']:
            self.ready(**{missing:0})
            m.cpu.mem_write(self.STATE+0xC,struct.pack('>I',1))
            m.call('NativeSave');m.call('NativeSaveWait')
            self.assertEqual(m.call('TestDirty'),1)
            self.assertEqual(struct.unpack('>I',m.cpu.mem_read(self.STATE+0x10,4))[0],0)

    def test_both_events_queue_through_match_unload_then_commit_to_ready_native_pipeline(self):
        m=self.m;m.install_hook(0x8001CC84,0x80481000)
        m.call('Settings_Set',18,0,2);m.call('Settings_Set',19,4,1)
        saved=m.record()
        self.assertEqual(m.call('TestDirty'),0)
        m.call('NativeSave');m.call('Settings_CommitPending')
        self.assertEqual(m.call('TestDirty'),0)
        m.cpu.mem_write(self.STATE,bytes(0x68)) # Actual archive teardown resets native dirty.
        self.ready(card_state=3)
        m.call('Settings_CommitPending');self.assertEqual(m.call('TestDirty'),0)
        self.ready();m.call('Settings_CommitPending')
        self.assertEqual(m.call('TestDirty'),1)
        m.call('NativeSave')
        self.assertEqual(m.call('TestDirty'),0)
        self.assertEqual(struct.unpack('>I',m.cpu.mem_read(self.STATE+0x10,4))[0],1)
        self.assertEqual(m.record(),saved)
        self.assertEqual(m.read(18,0),2);self.assertEqual(m.read(19,4),1)
        m.call('Settings_CommitPending') # Acknowledge the accepted request, not merely the dirty mark.
        m.call('NativeSave');self.assertEqual(struct.unpack('>I',m.cpu.mem_read(self.STATE+0x10,4))[0],0)
        m.call('Settings_CommitPending');self.assertEqual(m.call('TestDirty'),0)

    def test_safe_commit_respects_identity_and_real_ready_state(self):
        m=self.m;m.call('Settings_Set',18,4,0)
        for missing in ['enable','icons','work','buffer']:
            self.ready(**{missing:0});m.call('Settings_CommitPending')
            self.assertEqual(m.call('TestDirty'),0)
        self.ready();m.cpu.mem_write(0x80000000,b'GTME01')
        m.call('Settings_CommitPending');self.assertEqual(m.call('TestDirty'),0)
        m.cpu.mem_write(0x80000000,b'TMTE01');m.call('Settings_CommitPending')
        self.assertEqual(m.call('TestDirty'),1)

    def test_commit_retry_survives_leaving_menu_before_native_request_acceptance(self):
        m=self.m;m.call('Settings_Set',19,0,15)
        self.ready();m.call('Settings_CommitPending');self.assertEqual(m.call('TestDirty'),1)

    def test_unrelated_inflight_request_cannot_acknowledge_unqueued_match_edits(self):
        m=self.m;m.call('Settings_Set',19,4,1)
        self.ready();m.cpu.mem_write(self.STATE+0x10,struct.pack('>I',1))
        m.call('Settings_CommitPending')
        self.assertEqual(m.call('TestDirty'),1)
        m.cpu.mem_write(self.STATE,bytes(0x68)) # Leave before the next native poll.
        self.ready();m.call('Settings_CommitPending');self.assertEqual(m.call('TestDirty'),1)


class EventSelectionTests(unittest.TestCase):
    def test_page_and_selection_round_trip_without_changing_neighbors(self):
        m = Machine(); m.init()
        original = m.record()
        for page in range(4):  # Minigames, General Tech, Character-specific Tech, Doubles.
            for event in range(64):
                m.write(2, 0, page); m.write(26, 0, event)
                self.assertEqual((m.read(2), m.read(26)), (page, event))
                self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 0)
                self.assertEqual(m.record()[:5] + m.record()[6:], original[:5] + original[6:])
        self.assertEqual(m.write(26, 0, 64), 0)

    def test_native_init_restores_selection_and_preserves_context(self):
        for selected, expected in [(0, 0), (12, 12), (63, 0)]:
            m = Machine(); m.init(); m.write(26, 0, selected)
            # Native hook invokes page count through the existing function table.
            m.cpu.mem_write(0x102000, bytes.fromhex("386000144e800020"))
            m.cpu.mem_write(0x80300000 - 200 + 5 * 4, struct.pack(">I", 0x102000))
            m.cpu.mem_write(0x80300000 - 0x77C0, struct.pack(">I", RECORD - 0x1F24))
            m.install_hook(0x8024e858)
            for n in range(3, 32): m.cpu.reg_write(gpr(n), 100 + n)
            m.cpu.reg_write(reg.UC_PPC_REG_CR, 0x24812481)
            m.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
            m.cpu.emu_start(0x8024e858, 0x8024e85C, count=300000)
            self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_PC), 0x8024e85C)
            for n in range(3, 32):
                self.assertEqual(m.cpu.reg_read(gpr(n)), expected if n == 30 else 100 + n)
            self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_CR), 0x24812481)
            self.assertEqual(m.read(26), expected)


class SettingsTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine()

    def tearDown(self):
        self.assertEqual(bytes(self.m.cpu.mem_read(RECORD - 8, 8)), b"\xA5" * 8)
        self.assertEqual(bytes(self.m.cpu.mem_read(RECORD + 44, 8)), b"\xA5" * 8)

    def test_defaults_and_all_overlay_slots(self):
        m = self.m
        m.init()
        self.assertEqual(m.record()[38:40], b"TY")
        for group in range(18):
            m.write(12, group, group % 11)
            m.write(13, group, (group + 3) % 11)
        for group in range(18):
            self.assertEqual(m.read(12, group), group % 11)
            self.assertEqual(m.read(13, group), (group + 3) % 11)
        self.assertEqual(m.record()[40:44], b"\0" * 4)

    def test_sweetspot_guides_default_on_and_only_change_their_own_bit(self):
        m = self.m; m.init()
        self.assertEqual(m.read(25), 1)
        # Existing format-3 event preferences and global flags stay intact.
        m.write(18, 0, 4); m.write(19, 0, 199); m.write(21, 0, 2)
        m.write(24, 0, 20); m.write(11, 8, 1)
        before = m.record()
        self.assertEqual(m.write(25, 0, 0), 1)
        expected = bytearray(before); expected[40] |= 0x80
        self.assertEqual(m.record(), bytes(expected))
        self.assertEqual(m.read(25), 0)
        self.assertEqual(m.write(25, 0, 0), 0)
        m.write(20, 0, 1); m.write(20, 1, 1)
        self.assertEqual(m.read(25), 0)  # Sibling event resets cannot enable it.
        self.assertEqual(m.write(25, 0, 1), 1)
        self.assertEqual(m.read(25), 1)

    def test_sweetspot_camera_is_independent_and_survives_other_event_edits(self):
        m = self.m; m.init()
        self.assertEqual(m.read(32), 0)
        m.write(18, 0, 4); m.write(19, 0, 199); m.write(21, 0, 2)
        m.write(25, 0, 0); m.write(24, 1, 20)
        before = m.record()
        self.assertEqual(m.write(32, 0, 1), 1)
        expected = bytearray(before); expected[43] |= 0x80
        self.assertEqual(m.record(), bytes(expected))
        self.assertEqual(m.write(32, 0, 1), 0)
        m.write(20, 0, 1); m.write(20, 1, 1)
        for layout in range(3):
            m.write(21, 0, layout)
            self.assertEqual(m.read(32), 1)
            self.assertEqual(m.read(25), 0)
        before = m.record()
        self.assertEqual(m.write(32, 0, 0), 1)
        expected = bytearray(before); expected[43] &= ~0x80
        self.assertEqual(m.record(), bytes(expected))

    def test_sweetspot_camera_rejects_invalid_edits_and_defaults_older_formats(self):
        m = self.m; m.init(); before = m.record()
        for index, value in [(1, 0), (0, 2), (0, 0xFFFFFFFF)]:
            self.assertEqual(m.write(32, index, value), 0)
            self.assertEqual(m.record(), before)
        self.assertEqual(m.read(32, 1), 0)
        for version in (1, 2):
            old = bytearray(before); old[10] = version << 6; old[43] = 0xFF
            m.put(old)
            self.assertEqual(m.call('TMSettings_Prepare', RECORD, 1), 1)
            self.assertEqual(m.read(32), 0)

    def test_sweetspot_camera_read_is_clean_and_foreign_future_records_are_preserved(self):
        m = self.m; m.init()
        self.assertEqual(m.call('Settings_Get', 32, 0), 0)
        self.assertEqual(m.call('TestDirty'), 0)
        m.call('Settings_Set', 32, 0, 1)
        saved = m.record()
        fresh = Machine(); fresh.put(saved)
        self.assertEqual(fresh.call('Settings_Get', 32, 0), 1)
        self.assertEqual(fresh.call('TestDirty'), 0)
        self.assertEqual(fresh.record(), saved)
        for foreign in (False, True):
            fresh = Machine(); record = bytearray(saved)
            if foreign: fresh.cpu.mem_write(0x80000000, b'GALE01')
            else: record[10] &= 0x3F  # Unsupported signed version zero.
            fresh.put(record)
            self.assertEqual(fresh.call('Settings_Get', 32, 0), 0)
            fresh.call('Settings_Set', 32, 0, 1)
            self.assertEqual(fresh.call('Settings_Get', 32, 0), 1)
            self.assertEqual(fresh.record(), bytes(record))

    def test_sweetspot_guides_reject_bad_values_and_default_old_saves_on(self):
        m = self.m; m.init(); before = m.record()
        for index, value in [(1, 0), (0, 2), (0, 0xFFFFFFFF)]:
            self.assertEqual(m.write(25, index, value), 0)
            self.assertEqual(m.record(), before)
        self.assertEqual(m.read(25, 1), 0)
        for version in (1, 2):
            old = bytearray(before); old[10] = version << 6; old[40] = 0xFF
            m.put(old)
            self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 1)
            self.assertEqual(m.read(25), 1)

    def test_sweetspot_guides_survive_fresh_service_without_dirtying_on_read(self):
        m = self.m; m.init()
        self.assertEqual(m.call("Settings_Get", 25, 0), 1)
        self.assertEqual(m.call("TestDirty"), 0)
        m.call("Settings_Set", 25, 0, 0)
        saved = m.record()
        fresh = Machine(); fresh.put(saved)
        self.assertEqual(fresh.call("Settings_Get", 25, 0), 0)
        self.assertEqual(fresh.call("TestDirty"), 0)
        self.assertEqual(fresh.record(), saved)
        fresh.call("Settings_Set", 25, 0, 1)
        self.assertEqual(fresh.call("Settings_Get", 25, 0), 1)

    # Escape ICs Grab's Actionable Flash (field 52): byte 37 bit 7, inverted like the guides.
    def test_escape_ic_flash_defaults_on_and_only_changes_its_own_bit(self):
        m = self.m; m.init()
        self.assertEqual(m.read(52), 1)
        m.write(24, 1, 20)  # The CPU character shares byte 37 (bits 1-5),
        m.write(18, 2, 4)   # and Ledgedash's criterion its bit 6.
        before = m.record()
        self.assertEqual(m.write(52, 0, 0), 1)
        expected = bytearray(before); expected[37] |= 0x80
        self.assertEqual(m.record(), bytes(expected))
        self.assertEqual((m.read(52), m.read(24, 1), m.read(18, 2)), (0, 20, 4))
        self.assertEqual(m.write(52, 0, 0), 0)
        m.write(24, 1, 3); m.write(18, 2, 1)  # Its neighbors' edits keep it,
        m.write(14, 28, 5)  # and so does OSD 28's color (slot 18), which ends in byte 37's bit 0.
        self.assertEqual(m.read(52), 0)
        self.assertEqual(m.write(52, 0, 1), 1)
        self.assertEqual((m.read(52), m.record()[37] & 0x80), (1, 0))

    def test_escape_ic_flash_rejects_bad_values_and_defaults_old_saves_on(self):
        m = self.m; m.init(); before = m.record()
        for index, value in [(1, 0), (0, 2), (0, 0xFFFFFFFF)]:
            self.assertEqual(m.write(52, index, value), 0)
            self.assertEqual(m.record(), before)
        self.assertEqual(m.read(52, 1), 0)
        for version in (1, 2):  # Their byte 37 padding was never this bit's.
            old = bytearray(before); old[10] = version << 6; old[37] = 0xFF
            m.put(old)
            self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 1)
            self.assertEqual(m.read(52), 1)

    def test_escape_ic_flash_survives_a_fresh_service_without_dirtying_on_read(self):
        m = self.m; m.init()
        self.assertEqual(m.call("Settings_Get", 52, 0), 1)
        self.assertEqual(m.call("TestDirty"), 0)
        m.call("Settings_Set", 52, 0, 0)
        saved = m.record()
        fresh = Machine(); fresh.put(saved)
        self.assertEqual(fresh.call("Settings_Get", 52, 0), 0)
        self.assertEqual(fresh.call("TestDirty"), 0)
        self.assertEqual(fresh.record(), saved)
        fresh.call("Settings_Set", 52, 0, 1)
        self.assertEqual(fresh.call("Settings_Get", 52, 0), 1)

    def test_global_trail_rows_do_not_use_enable_mask_bits(self):
        m = self.m
        m.init()
        m.write(0, 0, (1 << 2) | (1 << 4))
        self.assertEqual(m.read(16, 2), 0)
        self.assertEqual(m.read(16, 4), 0)
        m.write(16, 2, 1)
        m.write(16, 4, 1)
        self.assertEqual(m.read(11, 1), 1)
        self.assertEqual(m.read(11, 2), 1)
        self.assertEqual(m.read(0), (1 << 2) | (1 << 4))
        self.assertEqual(m.call("TestSettingsRow", 2), 1)
        self.assertEqual(m.call("TestSettingsRow", 4), 1)
        m.write(16, 2, 0)
        self.assertEqual(m.read(16, 4), 1)

    def test_global_rows_round_trip_all_four_states(self):
        for vf in (0, 1):
            for instant in (0, 1):
                saved = Machine()
                saved.init()
                saved.write(14, IDS[4], 7)
                saved.write(0, 0, saved.read(0) | (1 << 31))
                saved.write(16, 2, vf)
                saved.write(16, 4, instant)
                restored = Machine()
                restored.put(saved.record())
                self.assertEqual(restored.call("TestSettingsRow", 2), vf)
                self.assertEqual(restored.call("TestSettingsRow", 4), instant)
                self.assertEqual(restored.record(), saved.record())
                self.assertEqual(restored.read(14, IDS[4]), 7)
                self.assertEqual(restored.read(15, 31), 1)
                self.assertEqual(restored.call("TestDirty"), 0)

    def test_editing_one_global_row_preserves_sibling_and_other_settings(self):
        m = self.m
        m.init()
        m.write(14, IDS[4], 7)
        m.write(12, 16, 10)
        m.write(11, 5, 1)
        m.call("Settings_Set", 16, 4, 1)
        before = m.record()
        m.call("Settings_Set", 16, 2, 1)
        changed = m.record()
        self.assertEqual(changed[:10] + changed[11:], before[:10] + before[11:])
        self.assertEqual(m.read(16, 4), 1)
        self.assertEqual(m.read(11, 5), 1)
        m.call("Settings_Set", 15, IDS[2], 1)
        self.assertEqual(m.read(16, 2), 1)
        self.assertEqual(m.read(16, 4), 1)
        self.assertEqual(m.read(14, IDS[4]), 7)
        self.assertEqual(m.read(12, 16), 10)

    def test_colors_flags_controls_and_unknown_mask_bits(self):
        m = self.m
        m.init()
        m.write(0, 0, 1 << 31)
        for slot, osd in enumerate(IDS):
            m.write(14, osd, slot % 8)
        for slot, osd in enumerate(IDS):
            self.assertEqual(m.read(14, osd), slot % 8)
            self.assertEqual(m.read(15, osd), int(slot % 8 != 0))
        self.assertEqual(m.read(15, 31), 1)
        for flag in range(8):
            m.write(11, flag, 1)
        self.assertEqual(m.record()[10], 0xFF)
        self.assertEqual(m.record()[40] & 1, 1)
        m.write(4, 0, 4)
        m.write(5, 0, 5)
        self.assertEqual(m.record()[7], 0x54)
        m.write(15, IDS[2], 1)
        self.assertEqual(m.read(14, IDS[2]), 2)  # Boolean writer preserves an enabled Red choice.
        for field, index, value in [(4, 0, 5), (5, 0, 6), (11, 9, 1), (12, 18, 1), (14, 64, 1), (15, 32, 1)]:
            before = m.record()
            self.assertEqual(m.write(field, index, value), 0)
            self.assertEqual(m.record(), before)

    def test_legacy_migration_before_overwrite_and_idempotence(self):
        m = self.m
        legacy = bytearray(44)
        mask = (1 << 31) | (1 << IDS[4]) | 1
        legacy[:4] = mask.to_bytes(4, "big")
        legacy[4:12] = bytes([3, 2, 1, 0x54, 0x21, 0x11, 0xFF, 3])
        legacy[12:18] = bytes([0, 2, 16, 10, 0, 4])  # Duplicate group: last valid pair wins.
        legacy[28:34] = bytes([16, 9, 4, 8, 250, 250])
        m.put(legacy)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 1)
        self.assertEqual(m.read(0), mask)
        self.assertEqual(m.read(12, 0), 4)
        self.assertEqual(m.read(12, 16), 10)
        self.assertEqual(m.read(13, 16), 9)
        self.assertEqual(m.read(13, 4), 8)
        self.assertEqual(m.record()[10], 0xC0)
        self.assertEqual(m.record()[4:10], legacy[4:10])
        self.assertEqual(m.read(14, IDS[4]), 1)
        first = m.record()
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 0)
        self.assertEqual(m.record(), first)

    def test_repair_preserves_reserve_and_unassigned_palette_bits(self):
        m = self.m
        m.init()
        r = bytearray(m.record())
        r[4:10] = b"\xFF" * 6
        r[11:30] = b"\xFF" * 19
        r[37] = 0xFE
        r[40:44] = b"KEEP"
        m.put(r)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 2)
        # Byte 5's page is two bits, and since T10's Doubles page all four values
        # are pages. The Event Select Screen clamps the selection to its page.
        self.assertEqual(m.record()[4:6], b"\1\xFF")
        self.assertEqual(m.record()[7:10], b"\0\0\0")
        self.assertEqual(m.record()[12:30], b"\0" * 18)
        self.assertEqual(m.record()[37] & 0xFE, 0xFE)
        self.assertEqual(m.record()[40:44], b"K@EP")  # Invalid saved start=5 is repaired; free bits survive.

    def test_foreign_and_future_records_are_not_modified(self):
        m = self.m
        m.init()
        future = bytearray(m.record())
        future[10] = 0x3F
        future[12:38] = bytes(range(26))
        m.put(future)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 3)
        self.assertEqual(m.write(0, 0, 0xFFFFFFFF), 0)
        self.assertEqual(m.record(), future)
        self.assertEqual(m.call("Settings_Get", 0, 0), 0)
        m.call("Settings_Set", 15, IDS[0], 1)
        self.assertEqual(m.call("Settings_Get", 15, IDS[0]), 1)
        self.assertEqual(m.call("TestDirty"), 0)
        self.assertEqual(m.record(), future)
        for identity in (b"GTME01", b"GALE01", b"TYRE01", b"TMTE99"):
            m.cpu.mem_write(0x80000000, identity)
            self.assertEqual(m.call("Settings_Status"), 4)
            m.call("Settings_Set", 12, 0, 5)
            self.assertEqual(m.record(), future)

    def test_random_legacy_data_stays_bounded_and_valid(self):
        m = self.m
        rng = random.Random(721)
        for _ in range(50):
            legacy = bytearray(rng.randbytes(44))
            legacy[38:40] = b"\0\0"
            m.put(legacy)
            self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 1)
            self.assertEqual(m.read(0), int.from_bytes(legacy[:4], "big"))
            for actor, field in [(0, 12), (1, 13)]:
                expected = [0] * 18
                for pair in range(8):
                    group, choice = legacy[12 + actor * 16 + pair * 2:14 + actor * 16 + pair * 2]
                    if group < 17 and 0 < choice < 11:
                        expected[group] = choice
                for group in range(18):
                    self.assertEqual(m.read(field, group), expected[group])
            self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 0)

    def test_native_hook_preserves_registers(self):
        m = self.m
        m.init()
        m.write(0, 0, 0x81234567)
        m.call("TestSeedXER")
        xer = m.call("TestReadXER")
        for n in range(32):
            if n not in (1, 2):
                m.cpu.reg_write(gpr(n), 0x12340000 + n)
        before = {n: m.cpu.reg_read(gpr(n)) for n in range(32)}
        m.cpu.reg_write(reg.UC_PPC_REG_CR, 0xABCD1234)
        m.cpu.reg_write(reg.UC_PPC_REG_CTR, 0x12345678)
        fp_regs = [getattr(reg, f"UC_PPC_REG_FPR{n}") for n in range(14)]
        for n, fp in enumerate(fp_regs):
            m.cpu.reg_write(fp, 0x3FF0000000000000 + n)
        m.cpu.mem_write(0x80300000 - 200 + 27 * 4, struct.pack(">I", m.symbols["TestClobberGet"]))
        m.call("TestSettingsRead")
        self.assertEqual(m.cpu.reg_read(gpr(4)), 0x81234567)
        for n in range(32):
            if n != 4:
                self.assertEqual(m.cpu.reg_read(gpr(n)), before[n], f"r{n}")
        self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_CR), 0xABCD1234)
        self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_CTR), 0x12345678)
        self.assertEqual(m.call("TestReadXER"), xer)
        for n, fp in enumerate(fp_regs):
            self.assertEqual(m.cpu.reg_read(fp), 0x3FF0000000000000 + n)
        m.call("TestSettingsWrite", IDS[5], 1)
        self.assertEqual(m.call("Settings_Get", 15, IDS[5]), 1)
        self.assertEqual(m.call("TestDirty"), 0)  # Match edit is queued, not sent to an unloaded card service.


class CharacterPreferenceTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine(); self.m.init()

    def test_every_playable_pair_survives_reload_and_neighbor_edits(self):
        m=self.m
        for human in range(26):
            for cpu in range(26):
                m.write(24,0,human); m.write(24,1,cpu)
                m.write(3,0,(human+cpu)%2)
                for id in IDS: m.write(14,id,(human+cpu+id)%8)
                m.write(18,4,human%2);m.write(19,4,cpu%2);m.write(21,0,cpu%3)
                saved=m.record(); fresh=Machine();fresh.put(saved)
                fresh.call('TMSettings_Prepare',RECORD,1)
                self.assertEqual((fresh.read(24,0),fresh.read(24,1)),(human,cpu))
                self.assertEqual(fresh.read(3),(human+cpu)%2)
        self.assertEqual(bytes(m.cpu.mem_read(RECORD-8,8)),b'\xA5'*8)
        self.assertEqual(bytes(m.cpu.mem_read(RECORD+44,8)),b'\xA5'*8)

    def test_old_padding_invalid_ids_and_foreign_save(self):
        m=self.m;r=bytearray(m.record());r[37]=0xFF;m.put(r)
        self.assertEqual(m.read(24,0),0xFFFFFFFF);self.assertEqual(m.read(24,1),0xFFFFFFFF)

        self.assertEqual(m.write(24,0,26),0);self.assertEqual(m.write(24,2,2),0)
        m.write(24,0,0);self.assertEqual(m.read(24,1),0xFFFFFFFF)
        m.write(24,1,25);m.write(24,0,0xFFFFFFFF)
        self.assertEqual(m.read(24,0),0xFFFFFFFF);self.assertEqual(m.read(24,1),25)
        saved=m.record();self.assertEqual(m.call('TMSettings_Prepare',RECORD,0),4)
        self.assertEqual(m.record(),saved)
        r=bytearray(saved);r[6]=0xBE;r[37]|=0x3E;m.put(r)
        m.call('TMSettings_Prepare',RECORD,1)
        self.assertEqual(m.read(24,0),0xFFFFFFFF);self.assertEqual(m.read(24,1),0xFFFFFFFF)

    def test_unsupported_and_unsigned_records_reject_character_writes(self):
        m=self.m
        for version,signature in [(0,b'TY'),(2,b'TY'),(3,b'XX')]:
            r=bytearray(m.record());r[10]=(r[10]&63)|(version<<6);r[38:40]=signature;m.put(r)
            before=m.record()
            self.assertEqual(m.write(24,0,2),0);self.assertEqual(m.write(24,1,20),0)
            self.assertEqual(m.record(),before)

    def test_restore_constraints_costumes_and_forced_events_do_not_replace_choices(self):
        m=self.m;backup=0x8045A6C0+3344
        m.cpu.mem_write(backup+104,b'\x21');m.cpu.mem_write(backup+140,b'\x21')
        m.call('Settings_Characters',0,-1,-1,1,0)
        self.assertEqual(bytes(m.cpu.mem_read(backup+104,1)),b'\x02')
        self.assertEqual(bytes(m.cpu.mem_read(backup+140,1)),b'\x02')
        m.cpu.mem_write(backup+104,b'\x14');m.cpu.mem_write(backup+140,b'\x09')
        m.cpu.mem_write(backup+107,b'\x03');m.cpu.mem_write(backup+143,b'\x04')
        m.call('Settings_Characters',1,-1,-1,1,0)
        saved=m.record();fresh=Machine();fresh.put(saved)
        fresh.cpu.mem_write(0x8045A6C0+0x1AE0,bytes(m.cpu.mem_read(0x8045A6C0+0x1AE0,88)))
        fresh.call('Settings_Characters',0,-1,-1,1,0)
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+104,1)),b'\x14')
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+140,1)),b'\x09')
        # Costumes persist with their character across a reboot.
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+107,1)),b'\x03')
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+143,1)),b'\x04')
        fresh.cpu.mem_write(backup+107,b'\x03');fresh.call('Settings_Characters',0,-1,-1,1,0)
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+107,1)),b'\x03')
        # Peach-only exercise and Fox-only CPU: local fallback, no global overwrite.
        fresh.call('Settings_Characters',0,1<<4,1<<10,0,0)
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+104,1)),b'\x0C')
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+140,1)),b'\x02')
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+107,1)),b'\0')
        fresh.call('Settings_Characters',1,1<<4,1<<10,0,0)
        self.assertEqual((fresh.call('Settings_Get',24,0),fresh.call('Settings_Get',24,1)),(20,9))
        fresh.call('Settings_Characters',0,-1,-1,1,0)
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+104,1)),b'\x14')
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+107,1)),b'\x03')  # Saved costume returns with Falco.
        fresh.cpu.mem_write(backup+104,b'\x21');fresh.call('Settings_Characters',1,-1,-1,1,0)
        self.assertEqual(fresh.call('Settings_Get',24,0),20)

    def test_a_cpu_list_starts_on_the_events_default_when_the_saved_cpu_is_off_it(self):
        # Powershield's CPU list: Falco (CSS icon 9) and Samus (14). Its default is Falco (external 20).
        m=self.m;backup=0x8045A6C0+3344;cpus=1<<9|1<<14
        m.cpu.mem_write(backup+140,b'\x09');m.cpu.mem_write(backup+143,b'\x02')
        m.call('Settings_Characters',1,-1,-1,1,0)  # Marth is the saved CPU.
        for default,expected in ((20,20),(0,16),(2,16)):  # Falco; none, or Fox, off the list: the lowest ID, Samus.
            with self.subTest(default=default):
                m.cpu.mem_write(backup+140,b'\x09')
                m.call('Settings_Characters',0,-1,cpus,1,default)
                self.assertEqual(bytes(m.cpu.mem_read(backup+140,1))[0],expected)
                self.assertEqual(bytes(m.cpu.mem_read(backup+143,1)),b'\0')  # Marth's costume isn't kept.
        # A saved CPU on the list wins over the default, and the human's slot ignores it.
        m.call('Settings_Characters',1,-1,-1,1,0)
        m.cpu.mem_write(backup+140,b'\x10');m.call('Settings_Characters',1,-1,-1,1,0)  # Samus is saved.
        m.cpu.mem_write(backup+104,b'\x09')
        m.call('Settings_Characters',0,1<<4,cpus,1,20)
        self.assertEqual(bytes(m.cpu.mem_read(backup+140,1))[0],16)
        self.assertEqual(bytes(m.cpu.mem_read(backup+104,1)),b'\x0C')  # Peach-only: her list, not the default.
        self.assertEqual(m.call('Settings_Get',24,1),16)

    def test_a_team_select_leaves_the_normal_characters_and_costumes_alone(self):
        m=self.m;backup=0x8045A6C0+3344
        m.cpu.mem_write(backup+104,b'\x02');m.cpu.mem_write(backup+107,b'\x03')
        m.cpu.mem_write(backup+140,b'\x09');m.cpu.mem_write(backup+143,b'\x04')
        m.call('Settings_Characters',1,-1,-1,1,0)
        record=m.record()
        # The select's exit backed up its team costumes, and other characters.
        m.cpu.mem_write(backup+104,b'\x14');m.cpu.mem_write(backup+107,b'\x01')
        m.cpu.mem_write(backup+140,b'\x02');m.cpu.mem_write(backup+143,b'\x02')
        m.call('Settings_RestoreCharacters')
        self.assertEqual(m.record(),record)
        self.assertEqual(bytes(m.cpu.mem_read(backup+104,4))[0::3],b'\x02\x03')
        self.assertEqual(bytes(m.cpu.mem_read(backup+140,4))[0::3],b'\x09\x04')
        self.assertEqual((m.call('Settings_Get',24,0),m.call('Settings_Get',38,0)),(2,3))
        # The same character in a team costume, the reported case.
        m.cpu.mem_write(backup+107,b'\x01');m.call('Settings_RestoreCharacters')
        m.call('Settings_Characters',0,-1,-1,1,0)
        self.assertEqual(bytes(m.cpu.mem_read(backup+107,1)),b'\x03')

    def test_a_team_select_with_nothing_saved_yet_saves_nothing(self):
        m=self.m;backup=0x8045A6C0+3344
        record=m.record()
        m.cpu.mem_write(backup+104,b'\x14');m.cpu.mem_write(backup+107,b'\x01')
        m.call('Settings_RestoreCharacters')
        self.assertEqual(m.record(),record)
        self.assertEqual(bytes(m.cpu.mem_read(backup+107,1)),b'\0')

    # The event CSS's data and each player's bytes, from the native code that
    # builds a door from them: c_kind, p_kind, costume and nametag.
    CSS=0x80497758;PLAYERS=CSS+0x70;P3,P4=9,10  # TM_GP_P3_CHARACTER, TM_GP_P4_CHARACTER
    NONE,GP,COSTUME=33,42,38  # No character, TM_SETTING_GRAB_PUNISH, TM_SETTING_COSTUME
    def native_css(self,m,hmn,cpu,hmn_kind=2,cpu_kind=2):
        # What ScenePrep_EventMode_CSS leaves: every player wiped, every door
        # closed, then the human and CPU restored with a stale CPU name tag.
        m.cpu.mem_write(self.CSS,struct.pack('>H',hmn+1))
        for i in range(6):
            m.cpu.mem_write(self.PLAYERS+i*36,bytes((self.NONE,3,0,0)))
            m.cpu.mem_write(self.PLAYERS+i*36+10,b'\x78')
        m.cpu.mem_write(self.PLAYERS+hmn*36,bytes((hmn_kind,)))
        m.cpu.mem_write(self.PLAYERS+cpu*36,bytes((cpu_kind,)))
        m.cpu.mem_write(self.PLAYERS+cpu*36+10,b'\0')
    def door(self,m,i):
        return tuple(bytes(m.cpu.mem_read(self.PLAYERS+i*36,2)))
    def set_doors(self,m,*doors):
        for i,(kind,player) in enumerate(doors):
            m.cpu.mem_write(self.PLAYERS+i*36,bytes((kind,player)))

    def test_a_team_select_opens_with_you_and_two_cpus_and_p4_closed_on_its_memory(self):
        m=self.m
        m.call('Settings_Set',self.GP,self.P3,16+1);m.call('Settings_Set',self.GP,self.P4,15+1)  # Samus and Puff.
        self.native_css(m,0,1,20,9)  # Falco and Marth, from the shared memory.
        m.call('Settings_OpenTeamSelect',1)
        self.assertEqual([self.door(m,i) for i in range(4)],[(20,0),(9,1),(16,1),(15,3)])
        self.assertEqual(bytes(m.cpu.mem_read(self.PLAYERS+46,1)),b'\x78')  # No stale tag on the CPU.
        self.assertEqual(self.door(m,4),(self.NONE,3))  # The sixth-player slots stay out of it.

    def test_co_op_passings_team_select_opens_you_a_second_human_and_a_cpu(self):
        m=self.m
        m.call('Settings_Set',self.GP,self.P3,16+1);m.call('Settings_Set',self.GP,self.P4,15+1)
        for hmn,doors in ((0,[(20,0),(9,0),(16,1),(15,3)]),(1,[(9,0),(20,0),(16,1),(15,3)])):
            with self.subTest(port=hmn+1):
                # The second human's door has the CPU teammate's memory, and the enemy P3's.
                self.native_css(m,hmn,0 if hmn else 1,20,9)
                m.call('Settings_OpenTeamSelect',2)
                self.assertEqual([self.door(m,i) for i in range(4)],doors)

    def test_a_team_select_on_a_fresh_save_starts_everyone_as_fox(self):
        m=self.m
        self.native_css(m,0,1)
        m.call('Settings_OpenTeamSelect',1)
        self.assertEqual([self.door(m,i) for i in range(4)],[(2,0),(2,1),(2,1),(2,3)])

    def test_a_team_select_keeps_you_on_your_own_port(self):
        m=self.m
        m.call('Settings_Set',self.GP,self.P3,16+1);m.call('Settings_Set',self.GP,self.P4,15+1)
        for hmn,doors in ((1,[(9,1),(20,0),(16,1),(15,3)]),(2,[(9,1),(16,1),(20,0),(15,3)]),(3,[(9,1),(16,1),(15,3),(20,0)])):
            with self.subTest(port=hmn+1):
                self.native_css(m,hmn,0,20,9)
                m.call('Settings_OpenTeamSelect',1)
                self.assertEqual([self.door(m,i) for i in range(4)],doors)

    def test_a_team_select_shows_a_saved_sheik_as_zelda(self):
        m=self.m
        self.native_css(m,0,1,19)
        m.call('Settings_OpenTeamSelect',1)
        self.assertEqual(self.door(m,0),(18,0))

    def test_starting_a_team_select_remembers_all_four_doors_across_a_reload(self):
        m=self.m;backup=0x8045A6C0+3344
        self.native_css(m,0,1)
        m.cpu.mem_write(self.CSS,struct.pack('>H',1))
        self.set_doors(m,(20,0),(9,1),(16,1),(15,1))
        m.call('Settings_SaveTeamSelect')
        fresh=Machine();fresh.put(m.record());fresh.cpu.mem_write(0x8045A6C0+0x1AE0,bytes(m.cpu.mem_read(0x8045A6C0+0x1AE0,88)))
        fresh.call('TMSettings_Prepare',RECORD,1)
        fresh.call('Settings_Characters',0,-1,-1,0,0)
        self.assertEqual(bytes(fresh.cpu.mem_read(backup+104,1))+bytes(fresh.cpu.mem_read(backup+140,1)),bytes((20,9)))
        self.native_css(fresh,0,1,20,9)
        fresh.call('Settings_OpenTeamSelect',1)
        self.assertEqual([self.door(fresh,i) for i in range(4)],[(20,0),(9,1),(16,1),(15,3)])

    def test_a_closed_or_empty_door_keeps_its_memory(self):
        m=self.m
        m.call('Settings_Set',self.GP,self.P3,16+1);m.call('Settings_Set',self.GP,self.P4,15+1);m.write(24,1,9)
        m.cpu.mem_write(self.CSS,struct.pack('>H',1))
        for p3,p4 in (((12,3),(26,1)),((33,3),(26,0))):
            self.set_doors(m,(20,0),(26,1),p3,p4)  # 26 is the CSS's no character.
            m.call('Settings_SaveTeamSelect')
            self.assertEqual((m.call('Settings_Get',self.GP,self.P3),m.call('Settings_Get',self.GP,self.P4),m.read(24,1)),(16+1,15+1,9))

    def test_a_team_select_only_touches_the_saved_costume_with_its_character(self):
        m=self.m;backup=0x8045A6C0+3344
        m.write(24,0,2);m.call('Settings_Set',self.COSTUME,0,3);m.write(24,1,9);m.call('Settings_Set',self.COSTUME,1,4)
        m.cpu.mem_write(self.CSS,struct.pack('>H',1))
        # The same characters, wearing team costumes: the case that was reported.
        for i,kind in enumerate((2,9)):
            m.cpu.mem_write(self.PLAYERS+i*36,bytes((kind,i,0,1)))
        m.cpu.mem_write(backup+107,b'\x01');m.cpu.mem_write(backup+143,b'\x01')  # The native backup.
        m.call('Settings_SaveTeamSelect')
        self.assertEqual((m.call('Settings_Get',self.COSTUME,0),m.call('Settings_Get',self.COSTUME,1)),(3,4))
        self.assertEqual(bytes(m.cpu.mem_read(backup+107,1))+bytes(m.cpu.mem_read(backup+143,1)),b'\x03\x04')
        # A new character can't keep the old one's costume.
        m.cpu.mem_write(self.PLAYERS,b'\x14')
        m.call('Settings_SaveTeamSelect')
        self.assertEqual((m.read(24,0),m.call('Settings_Get',self.COSTUME,0),m.read(24,1),m.call('Settings_Get',self.COSTUME,1)),(20,0,9,4))
        self.assertEqual(bytes(m.cpu.mem_read(backup+104,1))+bytes(m.cpu.mem_read(backup+107,1)),b'\x14\0')

    def test_a_saved_sheik_shown_as_zelda_stays_sheik_with_its_costume(self):
        m=self.m
        m.write(24,0,19);m.call('Settings_Set',self.COSTUME,0,3)
        m.cpu.mem_write(self.CSS,struct.pack('>H',1))
        self.set_doors(m,(18,0),(26,3),(26,3),(26,3))
        m.call('Settings_SaveTeamSelect')
        self.assertEqual((m.read(24,0),m.call('Settings_Get',self.COSTUME,0)),(19,3))

    DOOR_ZELDA,ZELDA,SHEIK=47,18,19  # TM_SETTING_DOOR_ZELDA and the external IDs.
    EVENT_BACKUP=0x8045A6C0+1330  # Where legacy events take your character from.
    def backup_kinds(self,m):
        backup=0x8045A6C0+3344
        return tuple(m.cpu.mem_read(backup+at,1)[0] for at in (104,140))
    def set_backup(self,m,hmn,cpu):
        backup=0x8045A6C0+3344
        m.cpu.mem_write(backup+104,bytes((hmn,)));m.cpu.mem_write(backup+140,bytes((cpu,)))
    def door_zelda(self,m,door):
        return m.call('Settings_Get',self.DOOR_ZELDA,door)

    def test_the_zelda_icon_means_sheik_unless_a_door_chose_zelda(self):
        m=self.m
        self.assertEqual(m.call('Settings_DoorCharacter',0,self.ZELDA),self.SHEIK)
        m.call('Settings_Set',self.DOOR_ZELDA,0,1)
        self.assertEqual(m.call('Settings_DoorCharacter',0,self.ZELDA),self.ZELDA)
        self.assertEqual(m.call('Settings_DoorCharacter',1,self.ZELDA),self.SHEIK)  # Each door its own.
        self.assertEqual(m.call('Settings_DoorCharacter',0,2),2)
        m.call('Settings_Set',self.DOOR_ZELDA,9,1)  # Not a door.
        self.assertEqual(self.door_zelda(m,9),0)

    def test_the_css_gets_the_icon_it_knows_and_the_door_remembers_the_form(self):
        m=self.m
        self.set_backup(m,self.SHEIK,self.ZELDA)
        m.call('Settings_LoadDoorForms')
        self.assertEqual(self.backup_kinds(m),(self.ZELDA,self.ZELDA))
        self.assertEqual((self.door_zelda(m,0),self.door_zelda(m,1)),(0,1))
        self.set_backup(m,self.ZELDA,2)
        m.call('Settings_LoadDoorForms')
        self.assertEqual(self.backup_kinds(m),(self.ZELDA,2))
        self.assertEqual((self.door_zelda(m,0),self.door_zelda(m,1)),(1,0))

    def test_a_pick_of_the_icon_comes_out_of_the_css_as_the_doors_form(self):
        m=self.m
        m.call('Settings_Set',self.DOOR_ZELDA,1,1)
        self.set_backup(m,self.ZELDA,self.ZELDA)
        m.cpu.mem_write(self.EVENT_BACKUP,bytes((self.ZELDA,)))
        m.call('Settings_ApplyDoorForms')
        self.assertEqual(self.backup_kinds(m),(self.SHEIK,self.ZELDA))
        self.assertEqual(m.cpu.mem_read(self.EVENT_BACKUP,1)[0],self.SHEIK)  # Legacy events start from this.
        m.call('Settings_Characters',1,-1,-1,1,0)
        self.assertEqual((m.read(24,0),m.read(24,1)),(self.SHEIK,self.ZELDA))

    def test_a_saved_form_survives_a_trip_through_the_css(self):
        m=self.m
        m.write(24,0,self.SHEIK);m.write(24,1,self.ZELDA)
        self.set_backup(m,2,2)
        m.call('Settings_Characters',0,-1,-1,1,0)
        m.call('Settings_LoadDoorForms')
        self.assertEqual(self.backup_kinds(m),(self.ZELDA,self.ZELDA))
        m.call('Settings_ApplyDoorForms')
        m.call('Settings_Characters',1,-1,-1,1,0)
        self.assertEqual((m.read(24,0),m.read(24,1)),(self.SHEIK,self.ZELDA))

    def test_a_team_select_remembers_each_doors_form(self):
        m=self.m
        m.cpu.mem_write(self.CSS,struct.pack('>H',1))
        m.call('Settings_Set',self.DOOR_ZELDA,2,1)
        self.set_doors(m,(self.ZELDA,0),(self.ZELDA,1),(self.ZELDA,1),(self.ZELDA,1))
        m.call('Settings_SaveTeamSelect')
        self.assertEqual((m.read(24,0),m.read(24,1)),(self.SHEIK,self.SHEIK))
        self.assertEqual((m.call('Settings_Get',self.GP,self.P3),m.call('Settings_Get',self.GP,self.P4)),
                         (self.ZELDA+1,self.SHEIK+1))
        self.native_css(m,0,1,self.ZELDA,self.ZELDA)
        m.call('Settings_OpenTeamSelect',1)
        self.assertEqual([self.door(m,i)[0] for i in range(4)],[self.ZELDA]*4)  # All the icon the CSS has.
        self.assertEqual([self.door_zelda(m,i) for i in range(4)],[0,0,1,0])

    def test_assembled_css_hooks_restore_and_commit_native_selected_characters(self):
        m=self.m;dol=(ROOT/'build/Start.dol').read_bytes()
        for section in range(18):
            offset,base,length=[struct.unpack_from('>I',dol,at+section*4)[0] for at in (0,0x48,0x90)]
            if base<=0x801B06B0 and 0x801B0880<=base+length:
                m.cpu.mem_write(0x801B06B0,dol[offset+0x801B06B0-base:offset+0x801B0880-base]);break
        # Only the unrelated native match-default initializer is stubbed.
        m.cpu.mem_write(0x80167B50,bytes.fromhex('4e800020'))
        m.cpu.mem_write(0x80300000-200+39*4,struct.pack('>I',m.symbols['TestEventCharacters']))
        m.cpu.reg_write(gpr(13),0x804D6D5C)
        m.cpu.mem_write(0x804D6D5C-30656,struct.pack('>I',0x8045A6C0))
        # CSS_Data is separate from the native scene controller pointer.
        globals_text=(ROOT/'ASM/Globals.s').read_text()
        import re
        css_offset=int(re.search(r'\.set CSS_Data,\s*(-?0x[\da-fA-F]+)',globals_text).group(1),16)
        m.cpu.mem_write((0x804D6D5C+css_offset)&0xFFFFFFFF,struct.pack('>I',0x80497758))
        m.cpu.reg_write(gpr(31),0x8045A6C0+1328)
        m.cpu.mem_write(0x8045A6C0+1328+6,b'\0')
        m.write(24,0,20);m.write(24,1,9)
        m.cpu.reg_write(gpr(4),23)
        start=m.install_hook(0x801BAA98)
        m.cpu.emu_start(start,0x801BAA9C,count=100000)
        self.assertEqual(bytes(m.cpu.mem_read(0x80497758+0x70,1)),b'\x14')
        self.assertEqual(bytes(m.cpu.mem_read(0x80497758+0x94,1)),b'\x09')
        # Restoring, then the team select's step once the characters are in.
        steps=m.symbols['test_character_steps']
        self.assertEqual(struct.unpack('>I',m.cpu.mem_read(steps,4))[0],0x13)
        m.cpu.mem_write(0x80497758+0x70,b'\x02');m.cpu.mem_write(0x80497758+0x94,b'\x0C')
        start=m.install_hook(0x801BAB18,0x80481000)
        m.cpu.emu_start(start,0x801BAB1C,count=100000)
        self.assertEqual((m.call('Settings_Get',24,0),m.call('Settings_Get',24,1)),(2,12))
        self.assertEqual(struct.unpack('>I',m.cpu.mem_read(steps,4))[0],0x132)


class EventPreferenceTests(unittest.TestCase):
    LEDGE = 18
    EGGS = 19
    RESET = 20
    defaults = {LEDGE: [0, 1, 0, 1, 1], EGGS: [12, 0, 1, 0, 0]}
    counts = {LEDGE: [5, 5, 7, 4, 2], EGGS: [200, 3, 2, 2, 2]}

    def setUp(self):
        self.m = Machine()
        self.m.init()

    def tearDown(self):
        self.assertEqual(bytes(self.m.cpu.mem_read(RECORD - 8, 8)), b"\xA5" * 8)
        self.assertEqual(bytes(self.m.cpu.mem_read(RECORD + 44, 8)), b"\xA5" * 8)

    def values(self, m):
        return {field: [m.read(field, i) for i in range(len(values))] for field, values in self.defaults.items()}

    def test_old_format_three_uses_read_only_defaults_until_first_edit(self):
        m = self.m
        old = bytearray(m.record())
        old[40:44] = b"\xf0\xff\xff\x9f"  # Initialization bit clear; Recent layout; arbitrary preference payload.
        m.put(old)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 0)
        self.assertEqual(self.values(m), self.defaults)
        self.assertEqual(m.record(), old)
        self.assertEqual(m.call("Settings_Get", self.EGGS, 4), 0)
        self.assertEqual(m.call("TestDirty"), 0)
        m.call("Settings_Set", self.LEDGE, 4, 0)
        self.assertEqual(m.call("TestDirty"), 0)  # Native dirty is deferred until card resources are ready.
        self.assertEqual(m.record()[:40], old[:40])
        self.assertEqual(m.record()[40] & 0x80, 0x80)
        self.assertEqual(m.record()[43] & 0x80, 0x80)
        self.assertEqual(self.values(m), {self.LEDGE: [0, 1, 0, 1, 0], self.EGGS: self.defaults[self.EGGS]})

    def test_every_supported_value_round_trips_without_changing_other_choices(self):
        m = self.m
        reserve = bytearray(m.record())
        reserve[40] |= 0x87
        reserve[43] |= 0x80
        m.put(reserve)
        for field, counts in self.counts.items():
            for index, count in enumerate(counts):
                for value in range(count):
                    before = self.values(m)
                    m.write(field, index, value)
                    before[field][index] = value
                    self.assertEqual(self.values(m), before)
                    prefix = bytearray(m.record()[:40])
                    prefix[37] &= ~0x40
                    self.assertEqual(prefix, reserve[:40])
                    self.assertEqual(m.record()[40] & 0x87, 0x87)
                    self.assertEqual(m.record()[43] & 0x80, 0x80)
                    saved = m.record()
                    self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 0)
                    self.assertEqual(m.record(), saved)

    def test_exact_packed_budget_and_free_bits(self):
        m = self.m
        r = bytearray(m.record()); r[40] = 0x87; r[43] = 0x80; m.put(r)
        for field, values in [(self.LEDGE, [4, 4, 3, 3, 0]), (self.EGGS, [199, 2, 0, 1, 1])]:
            for index, value in enumerate(values): m.write(field, index, value)
        self.assertEqual(m.record()[40:44], b"\xbf\xe4\xc7\x9a")
        self.assertEqual(m.record()[10] >> 6, 3)
        self.assertEqual(len(m.record()), 44)

    def test_galint_thresholds_reload_and_do_not_overlap_cpu_character_or_palette(self):
        m = self.m
        m.write(24, 1, 15)  # CPU character shares byte 37 with the new criterion bit.
        m.write(14, 28, 7)  # Final palette slot owns byte 37 bit 0.
        m.write(self.LEDGE, 0, 4); m.write(self.LEDGE, 1, 4)
        for criterion in range(7):
            m.write(self.LEDGE, 2, criterion)
            saved = m.record()
            fresh = Machine(); fresh.put(saved)
            self.assertEqual(fresh.call('Settings_Get',self.LEDGE,2),criterion)
            self.assertEqual(fresh.call('Settings_Get',24,1),15)
            self.assertEqual(fresh.call('Settings_Get',14,28),7)
            self.assertEqual([fresh.call('Settings_Get',self.LEDGE,i) for i in (0,1)],[4,4])
            self.assertEqual(fresh.record(),saved)

    def test_reject_invalid_writes_before_initializing_the_record(self):
        m = self.m
        before = m.record()
        for field, counts in self.counts.items():
            for index, count in enumerate(counts):
                for value in (count, 0xFFFFFFFF):
                    self.assertEqual(m.write(field, index, value), 0)
                    self.assertEqual(m.record(), before)
            self.assertEqual(m.write(field, len(counts), 0), 0)
            self.assertEqual(m.read(field, len(counts)), 0)
        for index, value in [(2, 1), (0, 0), (1, 2)]:
            self.assertEqual(m.write(self.RESET, index, value), 0)
        self.assertEqual(m.record(), before)

    def test_corrupt_initialized_values_repair_individually_and_idempotently(self):
        m = self.m
        r = bytearray(m.record()); r[40:44] = b"\xff\xff\xff\xff"; m.put(r)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 2)
        self.assertEqual(self.values(m), {self.LEDGE: [0, 1, 3, 3, 1], self.EGGS: [12, 0, 1, 1, 1]})
        self.assertEqual(m.record()[40:44], b"\xff\xc8\x0c\x9c")
        self.assertEqual(m.record()[:40], r[:40])
        saved = m.record()
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 0)
        self.assertEqual(m.record(), saved)

    def test_event_resets_preserve_sibling_preferences_flags_and_free_bits(self):
        m = self.m
        r = bytearray(m.record()); r[40] = 0x87; r[43] = 0x80; m.put(r)
        for field, counts in self.counts.items():
            for index, count in enumerate(counts): m.write(field, index, count - 1)
        eggs = self.values(m)[self.EGGS]
        m.write(self.RESET, 0, 1)
        self.assertEqual(self.values(m), {self.LEDGE: self.defaults[self.LEDGE], self.EGGS: eggs})
        m.write(self.LEDGE, 4, 0)
        ledge = self.values(m)[self.LEDGE]
        m.write(self.RESET, 1, 1)
        self.assertEqual(self.values(m), {self.LEDGE: ledge, self.EGGS: self.defaults[self.EGGS]})
        self.assertEqual(m.record()[40] & 0x87, 0x87)
        self.assertEqual(m.record()[43] & 0x80, 0x80)
        self.assertEqual(m.record()[:40], r[:40])

    def test_infinite_mode_and_hints_are_independent_and_survive_fresh_service(self):
        m = self.m
        m.call("Settings_Set", self.LEDGE, 4, 0)
        m.call("Settings_Set", self.EGGS, 4, 1)
        saved = m.record()
        fresh = Machine(); fresh.put(saved)
        self.assertEqual(fresh.call("Settings_Get", self.LEDGE, 4), 0)
        self.assertEqual(fresh.call("Settings_Get", self.EGGS, 4), 1)
        self.assertEqual(fresh.call("TestDirty"), 0)
        self.assertEqual(fresh.record(), saved)
        fresh.call("Settings_Set", self.LEDGE, 4, 1)
        self.assertEqual(fresh.call("Settings_Get", self.EGGS, 4), 1)

    def test_foreign_and_unsupported_records_only_use_private_event_preferences(self):
        for foreign in (False, True):
            m = Machine(); m.init()
            m.write(self.EGGS, 4, 1)
            if foreign: m.cpu.mem_write(0x80000000, b"GTME01")
            else:
                r = bytearray(m.record()); r[10] &= 0x3F; m.put(r)
            saved = m.record()
            self.assertEqual(m.call("Settings_Get", self.EGGS, 4), 0)
            m.call("Settings_Set", self.LEDGE, 4, 0)
            m.call("Settings_Set", self.EGGS, 4, 1)
            self.assertEqual(m.call("Settings_Get", self.EGGS, 4), 1)
            self.assertEqual(m.call("Settings_Get", self.LEDGE, 4), 0)
            self.assertEqual(m.record(), saved)
            self.assertEqual(m.call("TestDirty"), 0)


class OSDLayoutTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine(); self.m.init()

    def footer(self, object):
        return bytes(self.m.call("TestLayoutFooterChar", object, i) for i in range(120)).split(b"\0", 1)[0]

    def start(self, mode=1, ids=(0,1,8,16,20)):
        m = self.m
        for id in ids: m.write(14, id, 6)
        m.call("Settings_Set", 21, 0, mode)
        m.call("TestCueInit"); m.call("TestCueState", 0, 14, 1, 40, 100)
        m.call("TestLayoutInit"); m.call("TestLayoutTick", 0)

    def test_layout_bits_composite_choices_and_preferences_survive_reload(self):
        m = self.m
        r = bytearray(m.record()); r[40] = 0x87; r[43] = 0x80; m.put(r)
        m.write(18, 4, 0); m.write(19, 4, 1)
        before = m.record()
        for choice in range(6):
            m.call("Settings_Set", 22, 0, choice)
            self.assertEqual(m.call("Settings_Get", 22, 0), choice)
            self.assertLess(m.read(1), 4)
            self.assertEqual(m.read(18, 4), 0); self.assertEqual(m.read(19, 4), 1)
            self.assertEqual(m.record()[40:], bytes([before[40], before[41], before[42],
                (before[43] & ~0x60) | (max(0,choice-3) << 5)]))
            fresh = Machine(); fresh.put(m.record())
            self.assertEqual(fresh.call("Settings_Get", 22, 0), choice)
        m.call("Settings_Set", 21, 0, 2)
        self.assertEqual(m.call("Settings_Get", 22, 0), 5)
        m.write(20, 1, 1)
        self.assertEqual(m.read(21), 2)  # Egg reset cannot reset global layout.
        invalid = bytearray(m.record()); invalid[43] |= 0x60; m.put(invalid)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 2)
        self.assertEqual(m.read(21), 0)
        self.assertEqual(m.record()[43] & 0x80, 0x80)

    def test_page_selection_is_runtime_only_and_invalid_modes_are_rejected(self):
        m = self.m; before = m.record()
        m.call("Settings_Set", 23, 0, 12)
        self.assertEqual(m.call("Settings_Get", 23, 0), 12)
        self.assertEqual(m.record(), before); self.assertEqual(m.call("TestDirty"), 0)
        m.call("Settings_Set", 23, 0, 19)
        self.assertEqual(m.call("Settings_Get", 23, 0), 12)
        for field, value in [(21,3),(22,6)]: self.assertEqual(m.write(field,0,value),0)
        self.assertEqual(m.record(), before)

    def test_canonical_grid_and_panel_mapping_of_all_players_and_categories(self):
        m = self.m; ptr = 0x80406000
        m.call("TMOSD_MapReset",ptr,sum(1<<id for id in IDS))
        m.call("TMOSD_MapOwners",ptr,63)
        self.assertEqual(m.call("TMOSD_Count",ptr),114)
        self.assertEqual(m.call("TMOSD_PageCount",ptr,1),12)
        self.assertEqual(m.call("TMOSD_PageCount",ptr,2),13)
        for player in range(6):
            for slot, category in enumerate(IDS):
                key = m.call("TMOSD_Key",player,category)
                self.assertEqual(key,player*22+slot)
                self.assertEqual(m.call("TMOSD_Category",key),category)
                for mode, capacity in [(1,10),(2,9)]:
                    index=player*19+slot
                    self.assertEqual(m.call("TestLayoutCell",ptr,key,mode,0),index//capacity)
                    self.assertEqual(m.call("TestLayoutCell",ptr,key,mode,1),index%capacity)
        self.assertEqual(m.call("TMOSD_Key",0,64),21)
        self.assertEqual(m.call("TestLayoutCell",ptr,21,1,0),0xFFFFFFFF) # Non-space-animal roster has no JC slot.
        for player, category in [(-1,0),(6,0),(0,2)]:
            self.assertEqual(m.call("TMOSD_Key",player,category),0xFFFFFFFF)

    def test_new_owner_appends_without_moving_existing_slots(self):
        m = self.m; ptr = 0x80406000
        m.call("TMOSD_MapReset",ptr,(1<<0)|(1<<20));m.call("TMOSD_MapOwners",ptr,5)
        key = m.call("TMOSD_Key",2,20)
        before = [m.call("TestLayoutCell",ptr,key,1,i) for i in range(4)]
        m.call("TMOSD_MapOwners",ptr,7)
        self.assertEqual([m.call("TestLayoutCell",ptr,key,1,i) for i in range(4)],before)
        m.call("TMOSD_MapOwners",ptr,1)
        self.assertEqual(m.call("TMOSD_Count",ptr),6)  # Hidden owners retain their cells.

    def test_additive_asmash_category_maps_all_owners_and_preserves_old_cells_when_off(self):
        m=self.m;ptr=0x80406000
        old_mask=sum(1<<id for id in IDS)
        for enabled in (0,1,0):
            m.call("TMOSD_MapReset",ptr,old_mask|((1<<30) if enabled else 0))
            m.call("TMOSD_MapOwners",ptr,63)
            m.call("TMOSD_MapSplitOwners",ptr,63)
            self.assertEqual(m.call("TMOSD_Count",ptr),6*(20+enabled))
            for player in range(6):
                key=m.call("TMOSD_Key",player,30)
                self.assertEqual(key,player*22+19)
                self.assertEqual(m.call("TMOSD_Category",key),30)
                for mode,capacity in ((1,10),(2,9)):
                    if enabled:
                        index=player*21+20
                        self.assertEqual(m.call("TestLayoutCell",ptr,key,mode,0),index//capacity)
                        self.assertEqual(m.call("TestLayoutCell",ptr,key,mode,1),index%capacity)
                    else:
                        self.assertEqual(m.call("TestLayoutCell",ptr,key,mode,0),0xFFFFFFFF)
                        for slot,category in enumerate(IDS):
                            old_key=m.call("TMOSD_Key",player,category)
                            index=player*20+slot+(slot>4)
                            self.assertEqual(m.call("TestLayoutCell",ptr,old_key,mode,0),index//capacity)
                            self.assertEqual(m.call("TestLayoutCell",ptr,old_key,mode,1),index%capacity)

    def test_additive_act_oo_attack_category_follows_asmash_without_moving_old_cells(self):
        m=self.m;ptr=0x80406000
        old_mask=sum(1<<id for id in IDS)
        for enabled in (0,1):
            m.call("TMOSD_MapReset",ptr,old_mask|(1<<30)|((1<<27) if enabled else 0))
            m.call("TMOSD_MapOwners",ptr,63)
            self.assertEqual(m.call("TMOSD_Count",ptr),6*(20+enabled))
            for player in range(6):
                key=m.call("TMOSD_Key",player,27)
                self.assertEqual(key,player*22+20)
                self.assertEqual(m.call("TMOSD_Category",key),27)
                asmash=m.call("TMOSD_Key",player,30)
                index=player*(20+enabled)+19
                self.assertEqual(m.call("TestLayoutCell",ptr,asmash,1,0),index//10)
                self.assertEqual(m.call("TestLayoutCell",ptr,asmash,1,1),index%10)
                if enabled:
                    self.assertEqual(m.call("TestLayoutCell",ptr,key,1,0),(index+1)//10)
                    self.assertEqual(m.call("TestLayoutCell",ptr,key,1,1),(index+1)%10)
                else:
                    self.assertEqual(m.call("TestLayoutCell",ptr,key,1,0),0xFFFFFFFF)

    def test_wavedash_stick_symbol_follows_banked_layout_and_live_visibility(self):
        for mode in (1,2):
            self.m = Machine(); self.m.init(); self.start(mode,ids=(0,)); m = self.m
            obj = m.call("TestLayoutEmit",0,0,1,0)
            m.call("TestLayoutStick",obj); m.call("TestLayoutTick",1)
            m.call("OSD_MessageGX",obj,2)
            self.assertEqual(m.call("TestStickDraws"),1)
            self.assertEqual(m.call("TestStickPosition",0),(15 if mode == 2 else -38)&0xFFFFFFFF)
            self.assertEqual(m.call("TestStickPosition",1),14)
            m.call("Settings_Set",11,0,1); m.call("OSD_MessageGX",obj,2)
            self.assertEqual(m.call("TestStickDraws"),1)
            m.call("Settings_Set",11,0,0); m.call("OSD_MessageGX",obj,2)
            self.assertEqual(m.call("TestStickDraws"),2)

    def test_asmash_result_renders_in_all_layouts_and_does_not_move_existing_results(self):
        for mode in range(3):
            with self.subTest(mode=mode):
                self.m=Machine();self.m.init();self.start(mode,ids=(0,20));m=self.m
                wave=m.call("TestLayoutEmit",0,0,1,0)
                fast=m.call("TestLayoutEmit",0,20,2,20)
                m.call("TestLayoutTick",1)
                positions=[(m.call("TestLayoutX100",obj),m.call("TestLayoutY100",obj)) for obj in (wave,fast)]
                core=m.record()
                m.call("Settings_Set",14,30,6)
                self.assertEqual(m.record(),core)
                smash=m.call("TestLayoutEmit",0,30,1,70)
                m.call("TestLayoutTick",2)
                self.assertEqual(m.call("TestLayoutVisible",smash),1)
                self.assertEqual([(m.call("TestLayoutX100",obj),m.call("TestLayoutY100",obj)) for obj in (wave,fast)],positions)
                if mode==0:
                    self.assertEqual(m.call("TestLayoutRecent"),3)
                elif mode==1:
                    self.assertNotIn((m.call("TestLayoutX100",smash),m.call("TestLayoutY100",smash)),positions)
                else:
                    title=lambda row:bytes(m.call("TestLayoutFooterRowChar",smash,row,i) for i in range(33)).split(b"\0",1)[0]
                    self.assertEqual((title(0),title(1)),(b"A-Smash",b"Release"))
                    self.assertIn(b"1f",self.footer(smash))
                m.call("Settings_Set",14,30,0);m.call("TestLayoutTick",3)
                self.assertEqual(m.record(),core)
                self.assertEqual([(m.call("TestLayoutX100",obj),m.call("TestLayoutY100",obj)) for obj in (wave,fast)],positions)
                self.assertEqual(m.call("TestLayoutFreed"),int(mode>0))

    def test_asmash_master_and_cpu_suppression_cover_all_layouts_and_restore_saved_palette(self):
        for mode in range(3):
            with self.subTest(mode=mode):
                self.m=Machine();self.m.init();self.start(mode,ids=());m=self.m
                m.call("Settings_Set",14,30,6)
                m.call("TestCueState",2,14,1,40,100);m.call("TestCuePlayer",1,1,1)
                m.call("TestLayoutTick",1)
                human=m.call("TestLayoutEmit",0,30,1,70)
                cpu=m.call("TestLayoutEmit",1,30,2,70)
                m.call("TestLayoutTick",2)
                def hidden(obj):
                    message=struct.unpack(">I",m.cpu.mem_read(obj+0x2C,4))[0]
                    text=struct.unpack(">I",m.cpu.mem_read(message,4))[0]
                    m.call("OSD_MessageGX",obj,2)
                    hidden_value=bytes(m.cpu.mem_read(text+0x4D,1))[0]
                    # Separate panel title/timing Texts must obey the same
                    # draw-time suppression as the producer's original Text.
                    for offset in (0x58,0x8C):
                        extra=struct.unpack(">I",m.cpu.mem_read(message+offset,4))[0]
                        if extra:self.assertEqual(bytes(m.cpu.mem_read(extra+0x4D,1))[0],hidden_value)
                    return hidden_value
                self.assertEqual((hidden(human),hidden(cpu)),(0,0))
                m.call("Settings_Set",11,0,1)
                self.assertEqual((hidden(human),hidden(cpu)),(1,1))
                m.call("Settings_Set",11,0,0);m.call("Settings_Set",11,8,1)
                self.assertEqual((hidden(human),hidden(cpu)),(0,1))
                m.call("Settings_Set",11,8,0)
                self.assertEqual((hidden(human),hidden(cpu)),(0,0))
                self.assertEqual(m.call("Settings_Get",14,30),6)
                saved=m.record();option=0x80407000
                m.cpu.mem_write(option,struct.pack('>h',1))
                m.call('OSD_SetEventSuppression',option)
                self.assertEqual((hidden(human),hidden(cpu)),(1,1))
                m.call('TestLayoutTick',3)
                m.cpu.mem_write(option,bytes(2))
                self.assertEqual((hidden(human),hidden(cpu)),(0,0))
                m.cpu.mem_write(option,struct.pack('>h',1))
                m.call('OSD_SetEventSuppression',0)  # Event exit/scene cleanup releases it.
                self.assertEqual((hidden(human),hidden(cpu)),(0,0))
                self.assertEqual(m.record(),saved)
    def test_repeated_results_retain_positions_and_do_not_expire_in_both_styles(self):
        for mode in (1,2):
            self.m = Machine();self.m.init();self.start(mode)
            m = self.m
            wave=m.call("TestLayoutEmit",0,0,1,0);fast=m.call("TestLayoutEmit",0,20,2,20)
            m.call("TestLayoutTick",1)
            before=[m.call("TestLayoutX100",wave),m.call("TestLayoutY100",wave)]
            for frame in range(2,125):m.call("TestLayoutTick",frame)
            self.assertEqual(m.call("TestLayoutAge",wave),120)
            self.assertEqual(m.call("TestLayoutVisible",wave),1)
            self.assertNotIn(b"last",self.footer(wave));self.assertNotIn(b"new",self.footer(wave))
            self.assertEqual(m.call("TestLayoutFreed"),0)
            m.call("TestLayoutEmit",0,20,3,20);m.call("TestLayoutTick",125)
            self.assertEqual([m.call("TestLayoutX100",wave),m.call("TestLayoutY100",wave)],before)
            self.assertEqual(m.call("TestLayoutFreed"),1)

    def test_manual_pages_do_not_follow_new_results_or_expiration(self):
        self.start(1,IDS);m=self.m
        object=m.call("TestLayoutEmit",0,16,1,16);m.call("TestLayoutTick",1)
        self.assertEqual(m.call("TestLayoutVisible",object),0)
        self.assertEqual(m.call("Settings_Get",23,0),0)
        m.call("Settings_Set",23,0,1);m.call("TestLayoutTick",2)
        self.assertEqual(m.call("TestLayoutVisible",object),1)
        for frame in range(3,130):m.call("TestLayoutTick",frame)
        self.assertEqual(m.call("Settings_Get",23,0),1)
        self.assertLessEqual(m.call("TestLayoutLiveText"),21)
        m.call("Settings_Set",23,0,18);m.call("TestLayoutTick",130)
        self.assertEqual(m.call("Settings_Get",23,0),1)  # Clamp invalid explicit page, no cycling.

    def test_pause_duplicate_ticks_and_stock_generation_preserve_new_result(self):
        self.start(2);m=self.m
        old=m.call("TestLayoutEmit",0,20,1,20);m.call("TestLayoutTick",1)
        age=m.call("TestLayoutAge",old)
        for _ in range(4):m.call("TestLayoutTick",1)
        self.assertEqual(m.call("TestLayoutAge",old),age)
        m.call("TestLayoutPause",2);m.call("TestLayoutTick",2)
        self.assertEqual(m.call("TestLayoutAge",old),age)
        m.call("TestLayoutPause",0);m.call("TestLayoutSpawn",0,7)
        fresh=m.call("TestLayoutEmit",0,20,2,20);m.call("TestLayoutTick",3)
        self.assertEqual(m.call("TestLayoutFreed"),1)
        self.assertEqual(m.call("TestLayoutVisible",fresh),1)
        self.assertNotIn(b"1f",self.footer(fresh))
        m.call("Message_LayoutClear")
        fresh=m.call("TestLayoutEmit",0,20,3,20);m.call("TestLayoutTick",0)
        self.assertEqual(m.call("TestLayoutVisible",fresh),1)
        self.assertNotIn(b"2f",self.footer(fresh))

    def test_panel_history_is_bounded_deduplicated_typed_and_cleared_for_subtypes(self):
        self.start(2);m=self.m
        for frame, result in enumerate([1,2,3,4],1):
            m.call("TestLayoutTick",frame)
            object=m.call("TestLayoutEmit",0,20,result,20);m.call("TestLayoutTick",frame)
        text=self.footer(object)
        self.assertIn(b"1f",text); self.assertIn(b"2f",text);self.assertIn(b"3f",text);self.assertIn(b"4f",text)
        self.assertIn(b"\x1bFFF000FF3f",text)  # Third timing remains yellow.
        encoded=m.native_text(text);m.native_width(encoded);m.native_subtexts([encoded])
        # Same callback update/value must not add another history item.
        object=m.call("TestLayoutEmit",0,20,4,20);m.call("TestLayoutTick",4)
        self.assertEqual(self.footer(object).count(b"4f"),1)
        object=m.call("TestLayoutEmit",0,20,1,64);m.call("TestLayoutTick",5)
        self.assertNotIn(b"2f",self.footer(object));self.assertNotIn(b"4f",self.footer(object))

    def test_panel_history_keeps_a_no_action_attempt_as_muted_dashes(self):
        self.start(2);m=self.m
        m.call("TestLayoutTick",1);m.call("TestLayoutEmit",0,16,3,5);m.call("TestLayoutTick",1)
        m.call("TestLayoutTick",2);blank=m.call("TestLayoutEmit",0,16,0,5);m.call("TestLayoutBlank",blank)
        m.call("TestLayoutTick",2)
        self.assertEqual(bytes(m.call("TestLayoutTimingChar",blank,i) for i in range(11)),b"\x1bB4BECDFF--")
        self.assertIn(b"3f",self.footer(blank));self.assertNotIn(b"0f",self.footer(blank))
        m.call("TestLayoutTick",3);latest=m.call("TestLayoutEmit",0,16,2,5);m.call("TestLayoutTick",3)
        rows=[bytes(m.call("TestLayoutFooterRowChar",latest,row,i) for i in range(20)).split(b"\0",1)[0] for row in (4,5)]
        self.assertEqual(rows,[b"\x1bB4BECDFF--",b"\x1bFFF000FF3f"])

    def test_panel_shows_a_missed_boost_grab_as_fail_and_its_frame_in_history_too(self):
        self.start(2,(14,));m=self.m
        m.call("TestLayoutTick",1);m.call("TestLayoutEmit",0,14,3,14);m.call("TestLayoutTick",1)
        m.call("TestLayoutTick",2);late=m.call("TestLayoutEmit",0,14,5,14);m.call("TestLayoutFailed",late,2)
        m.call("TestLayoutTick",2)
        self.assertEqual(bytes(m.call("TestLayoutTimingChar",late,i) for i in range(16)).split(b"\0",1)[0],
                         b"\x1bFFA2BAFFFAIL 5f")
        m.call("TestLayoutTick",3);latest=m.call("TestLayoutEmit",0,14,2,14);m.call("TestLayoutTick",3)
        rows=[bytes(m.call("TestLayoutFooterRowChar",latest,row,i) for i in range(20)).split(b"\0",1)[0] for row in (4,5)]
        self.assertEqual(rows,[b"\x1bFFA2BAFFFAIL 5f",b"\x1b00FFFFFF3f"])  # 3f is Boost Grab's cyan.

    def test_all_and_cpu_overrides_preserve_human_slot_coordinates(self):
        self.start(1);m=self.m
        human=m.call("TestLayoutEmit",0,20,1,20);m.call("TestLayoutTick",1)
        before=[m.call("TestLayoutX100",human),m.call("TestLayoutY100",human)]
        m.call("Settings_Set",11,0,1);m.call("OSD_MessageGX",human,2)
        m.call("Settings_Set",11,0,0);m.call("TestLayoutTick",2)
        self.assertEqual([m.call("TestLayoutX100",human),m.call("TestLayoutY100",human)],before)
        m.call("TestCueState",2,14,1,40,100);m.call("TestCuePlayer",1,1,1)
        cpu=m.call("TestLayoutEmit",1,0,1,0);m.call("TestLayoutTick",3)
        m.call("Settings_Set",11,8,1);m.call("OSD_MessageGX",cpu,2)
        m.call("TestLayoutTick",4)
        self.assertEqual([m.call("TestLayoutX100",human),m.call("TestLayoutY100",human)],before)
        self.assertNotIn(b"CPU2",self.footer(cpu))

    def test_each_match_opens_on_the_first_page(self):
        self.start(1,IDS);m=self.m
        m.call("Settings_Set",23,0,1);self.assertEqual(m.call("Settings_Get",23,0),1)
        m.call("TestLayoutInit")
        self.assertEqual(m.call("Settings_Get",23,0),0)

    def test_only_cpu_owned_cells_are_tagged_in_stable_layouts(self):
        for mode in (1,2):
            with self.subTest(mode=mode):
                self.m=Machine();self.m.init();self.start(mode);m=self.m
                m.call("TestLayoutTick",1)
                self.assertEqual(m.call("TestLayoutCPUTags"),0)  # Human-only match.
                m.call("TestCueState",2,14,1,40,100);m.call("TestCuePlayer",1,1,1)
                m.call("TestLayoutTick",2)
                tags=m.call("TestLayoutCPUTags")
                self.assertGreater(tags,0)
                cpu=m.call("TestLayoutEmit",1,0,1,0);m.call("TestLayoutTick",3)
                self.assertEqual(m.call("TestLayoutCPUTags"),tags)  # Results keep their tag.
                m.call("Settings_Set",11,8,1);m.call("TestLayoutTick",4)
                self.assertEqual(m.call("TestLayoutCPUTags"),0)  # CPU OSDs Off hides tags.
                m.call("Settings_Set",11,8,0);m.call("Settings_Set",21,0,0);m.call("TestLayoutTick",5)
                self.assertEqual(m.call("TestLayoutCPUTags"),0)  # Recent has no cells.

    def test_importing_old_recent_result_cannot_overwrite_a_fresh_native_result(self):
        self.start(0);m=self.m
        old=m.call("TestLayoutEmit",0,20,1,20)
        m.call("Settings_Set",21,0,2)
        fresh=m.call("TestLayoutEmit",0,20,2,20)
        self.assertEqual(m.call("Message_LayoutImport",old,0),1)
        m.call("TestLayoutTick",1)
        self.assertEqual(m.call("TestLayoutFreed"),1)
        self.assertEqual(m.call("TestLayoutVisible",fresh),1)
        self.assertIn(b"2f",self.footer(fresh));self.assertNotIn(b"1f",self.footer(fresh))

    def test_recent_imports_from_one_update_keep_queue_recency(self):
        self.start(0);m=self.m
        old=m.call("TestLayoutEmit",0,8,1,8)
        newer=m.call("TestLayoutEmit",0,8,2,8)
        m.call("Settings_Set",21,0,2)
        self.assertEqual(m.call("Message_LayoutImport",old,0),1)
        self.assertEqual(m.call("Message_LayoutImport",newer,0),1)
        m.call("TestLayoutTick",1)
        self.assertEqual(m.call("TestLayoutFreed"),1)
        self.assertIn(b"2f",self.footer(newer));self.assertIn(b"1f",self.footer(newer)) # Same-technique prior timing remains history.

    def test_compact_panel_large_result_and_vertical_previous_scores(self):
        self.start(2);m=self.m
        for frame in range(1,5):
            m.call("TestLayoutTick",frame)
            object=m.call("TestLayoutEmit",0,20,frame,20);m.call("TestLayoutTick",frame)
        self.assertEqual(m.call("TestLayoutFooterMetric",object,2,2),220)
        self.assertEqual(m.call("TestLayoutFooterMetric",object,0,2),105)
        for row, expected in [(4,b"3f"),(5,b"2f"),(6,b"1f")]:
            line=bytes(m.call("TestLayoutFooterRowChar",object,row,i) for i in range(40)).split(b"\0",1)[0]
            self.assertIn(expected,line)
            self.assertEqual(m.call("TestLayoutFooterMetric",object,row,0),730)
        self.assertEqual(m.call("TestLayoutFooterMetric",object,4,1),(-28)&0xFFFFFFFF)
        self.assertEqual(m.call("TestLayoutFooterMetric",object,5,1),0)
        map_ptr=0x80406000;m.call("TMOSD_MapReset",map_ptr,sum(1<<id for id in IDS));m.call("TMOSD_MapOwners",map_ptr,1)
        for key in range(5):self.assertEqual(m.call("TestLayoutCell",map_ptr,key,1,3),2070)
        self.assertEqual(m.call("TestLayoutCell",map_ptr,5,1,3),1405)

    def test_fox_falco_child_slots_keep_independent_results_history_and_shared_setting(self):
        for mode in (1,2):
            for kind in (1,22):
                self.m=Machine();self.m.init();self.start(mode,(8,))
                m=self.m;m.call('TestCueKind',0,kind);m.call('TestLayoutTick',1)
                out=m.call('TestLayoutEmit',0,8,1,8)
                jc=m.call('TestLayoutEmit',0,8,2,64);m.call('TestLayoutTick',2)
                self.assertEqual(m.call('TestLayoutFreed'),0)
                self.assertEqual(m.call('TestLayoutVisible',out),1);self.assertEqual(m.call('TestLayoutVisible',jc),1)
                self.assertNotEqual((m.call('TestLayoutX100',out),m.call('TestLayoutY100',out)),
                                    (m.call('TestLayoutX100',jc),m.call('TestLayoutY100',jc)))
                jc=m.call('TestLayoutEmit',0,8,3,64);m.call('TestLayoutTick',3)
                self.assertEqual(m.call('TestLayoutFreed'),1)
                self.assertEqual(m.call('TestLayoutVisible',out),1)
                if mode==2:
                    self.assertIn(b'2f',self.footer(jc));self.assertNotIn(b'1f',self.footer(jc))
                    self.assertNotIn(b'2f',self.footer(out))
                m.call('Settings_Set',11,0,1);m.call('TestLayoutTick',4)
                m.call('Settings_Set',11,0,0);m.write(14,8,0);m.call('TestLayoutTick',5)
                self.assertEqual(m.call('TestLayoutFreed'),3) # Disabling the one setting removes both.

    def test_split_mapping_reserves_child_before_any_result_and_changes_only_space_animals(self):
        m=self.m;ptr=0x80406000
        m.call('TMOSD_MapReset',ptr,(1<<8)|(1<<20));m.call('TMOSD_MapOwners',ptr,3)
        m.call('TMOSD_MapSplitOwners',ptr,1)
        self.assertEqual(m.call('TMOSD_Count',ptr),5)
        parent=m.call('TMOSD_MessageKey',0,8,8);child=m.call('TMOSD_MessageKey',0,8,64)
        self.assertEqual(m.call('TestLayoutCell',ptr,parent,1,1),0)
        self.assertEqual(m.call('TestLayoutCell',ptr,child,1,1),1)
        self.assertEqual(m.call('TestLayoutCell',ptr,m.call('TMOSD_Key',0,20),1,1),2)
        self.assertEqual(m.call('TMOSD_Category',child),8)
        self.assertEqual(m.call('TestLayoutCell',ptr,m.call('TMOSD_Key',1,64),1,0),0xFFFFFFFF)
        m.call('TMOSD_MapSplitOwners',ptr,63);m.call('TMOSD_MapReset',ptr,sum(1<<i for i in IDS))
        m.call('TMOSD_MapOwners',ptr,63);m.call('TMOSD_MapSplitOwners',ptr,63)
        self.assertEqual(m.call('TMOSD_Count',ptr),120)

    def test_panel_has_one_large_colored_timing_stream_and_no_status_line(self):
        self.start(2);m=self.m
        object=m.call('TestLayoutEmit',0,8,2,8)
        m.call('TestLayoutPrefix',object,3,1);m.call('TestLayoutTick',1)
        line=bytes(m.call('TestLayoutTimingChar',object,i) for i in range(112)).split(b'\0',1)[0]
        visible=[];i=0
        while i<len(line):
            if line[i]==0x1b:i+=9
            else:visible.append(chr(line[i]));i+=1
        self.assertEqual(''.join(visible),'3hl->1trn->2f')
        self.assertEqual(m.call('TestLayoutTimingScale',object),220)
        self.assertEqual(m.call('TestLayoutFooterMetric',object,0,2),105)
        self.assertEqual(m.call('TestLayoutFooterRowChar',object,7,0),0)
        self.assertEqual(m.call('TestLayoutFooterRowChar',object,3,0),0)
        m.native_width(m.native_text(line))
        m.native_rewrite_rows([line],[(0,b'\x1bFFA2BAFFFAIL'),(0,line)])
        m.call('Settings_Set',21,0,1);m.call('TestLayoutTick',2)
        self.assertEqual(self.footer(object),b'')
        self.assertEqual(m.call('TestLayoutTimingScale',object),0)

    def test_timing_presentation_objects_remain_bounded_across_repetition(self):
        self.start(2);m=self.m
        for frame in range(1,60):
            m.call('TestLayoutTick',frame)
            object=m.call('TestLayoutEmit',0,20,frame,20);m.call('TestLayoutPrefix',object,3,0)
            m.call('TestLayoutTick',frame)
        self.assertLessEqual(m.call('TestLayoutLiveText'),13)
        m.call('Message_LayoutClear');self.assertLessEqual(m.call('TestLayoutLiveText'),6)

    def test_switching_back_to_recent_releases_stable_ownership(self):
        self.start(2);m=self.m
        one=m.call("TestLayoutEmit",0,0,1,0);two=m.call("TestLayoutEmit",0,20,2,20)
        m.call("TestLayoutTick",1);m.call("Settings_Set",21,0,1);m.call("TestLayoutTick",2)
        self.assertEqual(m.call("TestLayoutVisible",one),1)
        m.call("Settings_Set",21,0,0);m.call("TestLayoutTick",3)
        self.assertEqual(m.call("TestLayoutRecent"),2)
        self.assertEqual(m.call("TestLayoutVisible",one),1)
        m.call("TestLayoutTick",4)
        self.assertEqual(m.call("TestLayoutRecent"),2)

    def cells(self, ptr, cells):
        """Apply a slot -> saved cell table (0 Auto, 1..30) to the map at ptr."""
        self.m.cpu.mem_write(ptr + 0x100, bytes(cells.get(slot, 0) for slot in range(22)))
        self.m.call("TMOSD_MapCells", ptr, ptr + 0x100)

    def where(self, ptr, player, id, mode=1):
        key = self.m.call("TMOSD_Key", player, id)
        return tuple(signed(self.m.call("TestLayoutCell", ptr, key, mode, i)) for i in (0, 1))

    def test_auto_osds_fill_the_earliest_free_top_row_cells(self):
        m=self.m;ptr=0x80406000
        m.call("TMOSD_MapReset",ptr,(1<<0)|(1<<1)|(1<<8)|(1<<16)|(1<<20));m.call("TMOSD_MapOwners",ptr,1)
        self.cells(ptr,{SLOT[0]:1,SLOT[20]:3,SLOT[16]:12})  # r1 c1, r1 c3, r3 c2.
        self.assertEqual([self.where(ptr,0,id) for id in (0,20,16,1,8)],[(0,0),(0,2),(0,11),(0,1),(0,3)])
        self.assertEqual(m.call("TMOSD_PageCount",ptr,1),1)
        # Placed OSDs keep their cells when anything turns off, and a cell placed
        # for an OSD that's off stays blank, so Auto OSDs never move into it.
        m.call("TMOSD_MapReset",ptr,(1<<0)|(1<<8)|(1<<16));m.call("TMOSD_MapOwners",ptr,1)
        self.assertEqual(self.where(ptr,0,20),(-1,-1))
        self.assertEqual([self.where(ptr,0,id) for id in (0,16,8)],[(0,0),(0,11),(0,1)])
        m.call("TMOSD_MapReset",ptr,(1<<0)|(1<<1)|(1<<3)|(1<<8)|(1<<16));m.call("TMOSD_MapOwners",ptr,1)
        self.assertEqual([self.where(ptr,0,id) for id in (1,3,8)],[(0,1),(0,3),(0,4)])  # r1 c3 skipped.

    def test_auto_fills_the_free_cells_among_placed_ones_before_a_new_page(self):
        # A Fox player's top two rows with only r2 c1 and r2 c3 left free.
        m=self.m;ptr=0x80406000;on=[0,8,14,16,18,20,27,30]
        reset=lambda ids:(m.call("TMOSD_MapReset",ptr,sum(1<<id for id in ids)),
                          m.call("TMOSD_MapOwners",ptr,1),m.call("TMOSD_MapSplitOwners",ptr,1))
        reset(on)
        self.cells(ptr,{SLOT[27]:1,SLOT[30]:2,SLOT[0]:3,JC_SLOT:4,SLOT[18]:5,SLOT[16]:7,SLOT[8]:9,SLOT[20]:10})
        self.assertEqual(self.where(ptr,0,14),(0,5))  # Boost Grab on Auto takes r2 c1, not page 2.
        self.assertEqual(m.call("TMOSD_PageCount",ptr,1),1)
        # Further Auto OSDs fill r2 c3, then the next page, in default order.
        reset(on+[1,5])
        self.assertEqual([self.where(ptr,0,id) for id in (1,5,14)],[(0,5),(0,7),(1,0)])
        self.assertEqual(m.call("TMOSD_PageCount",ptr,1),2)

    def test_auto_overflow_and_each_player_block_starting_on_its_own_page(self):
        m=self.m;ptr=0x80406000
        m.call("TMOSD_MapReset",ptr,sum(1<<id for id in IDS));m.call("TMOSD_MapOwners",ptr,3)
        self.cells(ptr,{SLOT[28]:30})  # Act OoHitstun alone at r6 c5.
        self.assertEqual(m.call("TMOSD_PageCount",ptr,1),4)  # 18 Auto per player: 10, then 8.
        for player,base in ((0,0),(1,2)):
            for rank,id in enumerate(id for id in IDS if id!=28):
                self.assertEqual(self.where(ptr,player,id),(base+rank//10,rank%10))
            self.assertEqual(self.where(ptr,player,28),(base,29))
        self.assertEqual([signed(m.call("TMOSD_PageOwner",ptr,1,page)) for page in range(5)],[0,0,1,1,-1])
        self.assertEqual(signed(m.call("TMOSD_PageOwner",ptr,2,0)),-1)  # Not used by the Panel.
        self.assertEqual(m.call("TMOSD_PageCount",ptr,2),5)

    def test_jc_shine_has_its_own_cell_and_leaves_it_blank_for_other_characters(self):
        m=self.m;ptr=0x80406000
        m.call("TMOSD_MapReset",ptr,(1<<8)|(1<<20));m.call("TMOSD_MapOwners",ptr,3);m.call("TMOSD_MapSplitOwners",ptr,1)
        self.cells(ptr,{SLOT[8]:6,JC_SLOT:11})  # Fighter-specific Tech r2 c1, JC Shine r3 c1.
        self.assertEqual((self.where(ptr,0,8),self.where(ptr,0,64)),((0,5),(0,10)))
        self.assertEqual((self.where(ptr,1,8),self.where(ptr,1,64)),((1,5),(-1,-1)))
        self.assertEqual(self.where(ptr,0,20),(0,0))  # Auto fills the first free cell.
        # On Auto, JC Shine follows Fighter-specific Tech, around placed cells.
        self.cells(ptr,{SLOT[0]:2})
        m.call("TMOSD_MapReset",ptr,(1<<0)|(1<<8)|(1<<20));m.call("TMOSD_MapOwners",ptr,1);m.call("TMOSD_MapSplitOwners",ptr,1)
        self.assertEqual([self.where(ptr,0,id)[1] for id in (0,8,64,20)],[1,0,2,3])

    def test_repeated_or_invalid_saved_cells_fall_back_to_auto(self):
        m=self.m;ptr=0x80406000
        m.call("TMOSD_MapReset",ptr,(1<<0)|(1<<1)|(1<<3));m.call("TMOSD_MapOwners",ptr,1)
        self.cells(ptr,{0:4,1:4,2:31})
        self.assertEqual([self.where(ptr,0,id)[1] for id in (0,1,3)],[3,0,1])
        self.cells(ptr,{})  # All Auto is the original order.
        self.assertEqual([self.where(ptr,0,id)[1] for id in (0,1,3)],[0,1,2])

    def test_six_rows_fit_on_screen_and_other_layouts_ignore_cells(self):
        m=self.m;ptr=0x80406000
        m.call("TMOSD_MapReset",ptr,sum(1<<id for id in IDS));m.call("TMOSD_MapOwners",ptr,1)
        self.cells(ptr,{slot:slot*5+slot%5+1 for slot in range(6)})  # One OSD per row.
        for row in range(6):
            key=m.call("TMOSD_Key",0,IDS[row])
            y=20.7-row*6.65 if row<5 else -19  # Row 6 drops below the stage, level with the percent HUD.
            self.assertEqual(signed(m.call("TestLayoutCell",ptr,key,1,2)),-2320+(row%5)*1160)
            self.assertAlmostEqual(signed(m.call("TestLayoutCell",ptr,key,1,3)),round(y*100),delta=1)
        # 5.15-unit boxes: rows 1-5 stay under the screen top (24.27) and above the
        # OSD clip (-16.18); row 6 is below that clip and above the screen bottom (-24.27).
        self.assertLess(20.7+2.575,24.27);self.assertGreater(20.7-4*6.65-2.575,-16.18)
        self.assertLess(-19+2.575,-16.18);self.assertGreater(-19-2.575,-24.27)
        for slot,id in enumerate(IDS):
            self.assertEqual(self.where(ptr,0,id,2),(slot//9,slot%9))

    def test_placeholders_are_freed_once_their_osd_has_a_result(self):
        m=self.m
        for slot,cell in ((SLOT[0],1),(SLOT[20],3),(SLOT[16],26)): m.call("Settings_Set",GRID_CELL,slot,cell)
        self.start(1)
        self.assertEqual(m.call("TestLayoutPlaceholders"),5)
        wave=m.call("TestLayoutEmit",0,0,1,0);m.call("TestLayoutTick",1)
        self.assertEqual(m.call("TestLayoutPlaceholders"),4)
        self.assertEqual(signed(m.call("TestLayoutX100",wave)),-2320)
        for frame,id in enumerate((1,8,16,20),2):
            m.call("TestLayoutEmit",0,id,frame,id);m.call("TestLayoutTick",frame)
        self.assertEqual(m.call("TestLayoutPlaceholders"),0)
        self.assertEqual(m.call("TestLayoutPageHidden"),1)  # One page.

    def test_osd_clip_lifts_only_while_fixed_grid_shows_its_bottom_row(self):
        m=self.m
        m.call("Settings_Set",GRID_CELL,SLOT[0],1)
        self.start(1)
        self.assertEqual(m.call("TestLayoutClip"),400)  # Nothing in row 6.
        m.call("Settings_Set",GRID_CELL,SLOT[16],26)  # r6 c1; cells are read at match start.
        self.start(1)
        self.assertEqual(m.call("TestLayoutClip"),480)  # Its placeholder is below the old clip.
        m.call("TestLayoutEmit",0,16,1,16);m.call("TestLayoutTick",1)
        self.assertEqual(m.call("TestLayoutClip"),480)  # And so is its result.
        m.write(14,16,0);m.call("TestLayoutTick",2)
        self.assertEqual(m.call("TestLayoutClip"),400)  # Turned off: the cell is blank.
        m.write(14,16,6);m.call("TestLayoutTick",3)
        self.assertEqual(m.call("TestLayoutClip"),480)
        for mode in (2,0):  # Practice Panel and Recent ignore cells and keep the clip.
            m.call("Settings_Set",21,0,mode);m.call("TestLayoutTick",4+mode)
            self.assertEqual(m.call("TestLayoutClip"),400)

    def test_assigned_cells_label_a_cpu_page_instead_of_tagging_cells(self):
        m=self.m
        m.call("Settings_Set",GRID_CELL,SLOT[0],1)
        self.start(1)
        m.call("TestCueState",2,14,1,40,100);m.call("TestCuePlayer",1,1,1);m.call("TestLayoutTick",1)
        page=lambda:bytes(m.call("TestLayoutPageChar",i) for i in range(40)).split(b"\0",1)[0]
        self.assertEqual(m.call("Message_LayoutPageCount"),2)
        self.assertEqual(page(),b"OSDs 1/2 - paused L/R: page")
        self.assertEqual(m.call("TestLayoutPageHidden"),0)
        m.call("Settings_Set",23,0,1);m.call("TestLayoutTick",2)
        self.assertEqual(page(),b"CPU OSDs 2/2 - paused L/R: page")
        self.assertEqual(m.call("TestLayoutCPUTags"),0)
        self.assertEqual(m.call("TestLayoutPlaceholders"),5)  # The CPU's cells on its own page.

    def test_native_editor_paging_does_not_use_the_opening_l_press_or_save_bits(self):
        m=self.m
        for id in IDS:m.write(14,id,6)
        m.call("Settings_Set",21,0,1);m.call("TestEditorInit")
        saved=m.record()
        m.call("TestEditorInput",MENU_L,0)  # Opening L is consumed without paging.
        self.assertEqual(m.call("Settings_Get",EDITOR_PAGE,0),0)
        m.call("TestEditorInput",MENU_R,0)
        self.assertEqual(m.call("Settings_Get",EDITOR_PAGE,0),1)
        self.assertEqual(m.call("Settings_Get",23,0),0)  # In-match OSD page is separate.
        self.assertEqual(m.record(),saved)


class TrailTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine()
        self.bank = 0x80401000
        self.sample = 0x80403000
        self.m.cpu.mem_write(self.bank - 8, b"\xA5" * (5132 + 16))
        self.m.call("TMTrail_Clear", self.bank)

    def tearDown(self):
        self.assertEqual(bytes(self.m.cpu.mem_read(self.bank - 8, 8)), b"\xA5" * 8)
        self.assertEqual(bytes(self.m.cpu.mem_read(self.bank + 5132, 8)), b"\xA5" * 8)

    def test_decay_lifetimes_and_soft_history(self):
        for mode, lifetime in enumerate([65, 35, 21, 1, 130]):
            self.assertEqual(self.m.call("TMTrail_Alpha", mode, 0), 216)
            for age in range(1, lifetime):
                alpha = self.m.call("TMTrail_Alpha", mode, age)
                self.assertGreater(alpha, 0)
                self.assertLessEqual(alpha, 84)
            self.assertEqual(self.m.call("TMTrail_Alpha", mode, lifetime), 0)
        self.assertEqual(self.m.call("TMTrail_Alpha", 5, 0xFFFFFFFF), 84)
        self.assertEqual(self.m.call("TMTrail_Alpha", 99, 0), 0)

    def test_translucent_keeps_the_fade_with_lower_alphas(self):
        m = self.m
        for mode, lifetime in [(2, 21), (3, 1)]:  # Very Fast and Instant, the global profiles.
            faint = mode | TRANSLUCENT_MODE
            self.assertEqual(m.call("TMTrail_Alpha", faint, 0), 96)
            for age in range(1, lifetime):
                alpha = m.call("TMTrail_Alpha", faint, age)
                self.assertGreater(alpha, 0)
                self.assertLessEqual(alpha, 32)
                self.assertLess(alpha, m.call("TMTrail_Alpha", mode, age))
            self.assertEqual(m.call("TMTrail_Alpha", faint, lifetime), 0)
        self.assertEqual([m.call("TMTrail_Alpha", 2 | TRANSLUCENT_MODE, age) for age in (5, 6, 20)], [32, 30, 1])
        self.assertEqual(m.call("TMTrail_Alpha", 6 | TRANSLUCENT_MODE, 0), 0)  # Disabled stays disabled.

    def test_union_global_priority_and_player_palette(self):
        self.assertEqual(self.m.call("TMTrail_Effective", 1, 1, 0, 1, 5), 2)
        self.assertEqual(self.m.call("TMTrail_Effective", 0, 1, 0, 1, 5), 3)
        self.assertEqual(self.m.call("TMTrail_Effective", 0, 0, 0, 1, 3), 3)
        self.assertEqual(self.m.call("TMTrail_Effective", 0, 0, 0, 0, 0), 6)
        self.assertEqual(self.m.call("TMTrail_Effective", 0, 0, 0, 1, 99), 6)
        # Translucent marks the global profiles; local trails stay opaque.
        self.assertEqual(self.m.call("TMTrail_Effective", 1, 1, 1, 1, 5), 2 | TRANSLUCENT_MODE)
        self.assertEqual(self.m.call("TMTrail_Effective", 0, 1, 1, 1, 5), 3 | TRANSLUCENT_MODE)
        self.assertEqual(self.m.call("TMTrail_Effective", 0, 0, 1, 1, 3), 3)
        self.assertEqual(self.m.call("TMTrail_Effective", 0, 0, 1, 0, 0), 6)
        for index, color in enumerate([0xFF4646C8, 0x4691FFC8, 0xFFE141C8, 0x4BE164C8]):
            self.assertEqual(self.m.call("TMTrail_PlayerColor", index, 0), color)
            self.assertEqual(self.m.call("TMTrail_PlayerColor", index, 1), 0xB4B4B4C8)
        self.assertEqual(self.m.call("TMTrail_PlayerColor", 99, 0), 0xB4B4B4C8)

    def add(self, frame, source=1, x=1.0):
        sample = struct.pack(">7f3I", x, 2, 3, 4, 5, 6, 2, 0xFF4646C8, frame, source)
        self.m.cpu.mem_write(self.sample, sample)
        self.m.call("TMTrail_Add", self.bank, self.sample)

    def next_index(self):
        return struct.unpack(">I", self.m.cpu.mem_read(self.bank + 5120, 4))[0]

    def test_pause_duplicate_capture_and_timeline_reset(self):
        self.assertEqual(self.m.call("TMTrail_BeginFrame", self.bank, 10), 1)
        self.add(10)
        self.assertEqual(self.m.call("TMTrail_BeginFrame", self.bank, 10), 0)
        self.assertEqual(self.next_index(), 1)
        self.assertEqual(self.m.call("TMTrail_BeginFrame", self.bank, 11), 1)
        self.add(11)
        self.assertEqual(self.next_index(), 1)  # Stationary/hitlag sample is refreshed, not stacked.
        self.add(11, source=2)
        self.assertEqual(self.next_index(), 2)
        self.m.call("TMTrail_BeginFrame", self.bank, 5)
        self.assertEqual(self.next_index(), 0)
        self.add(5)
        self.m.call("TMTrail_BeginFrame", self.bank, 20)
        self.assertEqual(self.next_index(), 0)

    def test_ring_wrap_is_bounded(self):
        for source in range(140):
            self.add(1, source)
        self.assertEqual(self.next_index(), 12)

    def test_damage_hue_keeps_equal_opacity_and_distinct_phase_history(self):
        m = self.m
        palettes = [(0xFF4646C8,0xFF00FFC8), (0xFFE141C8,0xFF8800C8),
                    (0x4691FFC8,0x00FFFFC8), (0x4BE164C8,0x39FF14C8), (0xB4B4B4C8,0xFFFFFFC8)]
        for base, accent in palettes:
            self.assertEqual(m.call("TMTrail_DamageColor", base, 0), (base & 0xFFFFFF00)|216)
            self.assertEqual(m.call("TMTrail_DamageColor", base, 3), (base & 0xFFFFFF00)|216)
            self.assertEqual(m.call("TMTrail_DamageColor", base, 15), (accent & 0xFFFFFF00)|216)
            self.assertEqual(m.call("TMTrail_DamageColor", base, 100), (accent & 0xFFFFFF00)|216)
            colors = [m.call("TMTrail_DamageColor", base, d) for d in [2,3,9,12,15]]
            self.assertNotEqual(colors[2], colors[3])  # Fox nair early/late phases remain distinct.
            for color in colors:
                self.assertEqual(m.call("TMTrail_SampleAlpha", 2, 0, color), 216)
                self.assertEqual(m.call("TMTrail_SampleAlpha", 2, 1, color), 84)
                self.assertEqual(m.call("TMTrail_SampleAlpha", 2, 21, color), 0)
                self.assertEqual(m.call("TMTrail_SampleAlpha", 3, 1, color), 0)
        strong = m.call("TMTrail_DamageColor", 0x4691FFC8, 12)
        weak = m.call("TMTrail_DamageColor", 0x4691FFC8, 9)
        for frame, color in [(0, strong), (1, weak)]:
            sample = struct.pack(">7f3I", 1,2,3,4,5,6,2,color,frame,1)
            m.cpu.mem_write(self.sample, sample)
            m.call("TMTrail_Add", self.bank, self.sample)
        self.assertEqual(self.next_index(), 2)
        self.assertEqual(struct.unpack(">I", m.cpu.mem_read(self.bank + 28, 4))[0], strong)
        self.assertEqual(struct.unpack(">I", m.cpu.mem_read(self.bank + 40 + 28, 4))[0], weak)


class GlobalTrailTests(unittest.TestCase):
    """The three global trail rows: Very Fast's and Instant's core bits, and
    Hitbox Trails See-Thru, TYEX word 80 bit 3, which draws whichever trail
    is on translucent."""
    extension = CARD + 0x1AE0

    def setUp(self):
        self.m = Machine()
        self.m.init()

    def set(self, flag, value):
        self.m.call("Settings_Set", 11, flag, value)

    def rows(self, m=None):
        m = m or self.m
        return [m.call("Settings_Get", 11, flag) for flag in TRAIL_FLAGS]

    def raw(self):
        """Core Very Fast, core Instant and TYEX Translucent."""
        return self.m.read(11, VF), self.m.read(11, INSTANT), self.m.cpu.mem_read(self.extension + 80, 1)[0] >> 3 & 1

    def card(self, m=None):
        """The name colors, the TYEX record and the core record."""
        m = m or self.m
        return bytes(m.cpu.mem_read(CARD + 0x1AC0, 0x7C)) + m.record()

    # Every combination of the three rows.
    states = [(vf, instant, translucent) for vf in (0, 1) for instant in (0, 1) for translucent in (0, 1)]

    def show(self, state):
        for flag in TRAIL_FLAGS:
            self.set(flag, 0)
        for flag, on in zip(TRAIL_FLAGS, state):
            if on: self.set(flag, 1)
        self.assertEqual(self.rows(), list(state))

    def test_rows_are_off_by_default_and_each_changes_only_its_own_bit(self):
        self.assertEqual((self.rows(), self.raw()), ([0, 0, 0], (0, 0, 0)))
        self.set(TRANSLUCENT, 1)  # On with no trail on: kept for the next one turned on.
        self.assertEqual((self.rows(), self.raw()), ([0, 0, 1], (0, 0, 1)))
        self.set(VF, 1)
        self.assertEqual((self.rows(), self.raw()), ([1, 0, 1], (1, 0, 1)))
        self.set(INSTANT, 1)  # Both On, translucent too.
        self.assertEqual((self.rows(), self.raw()), ([1, 1, 1], (1, 1, 1)))
        self.set(VF, 0)
        self.assertEqual((self.rows(), self.raw()), ([0, 1, 1], (0, 1, 1)))
        self.set(TRANSLUCENT, 0)
        self.assertEqual((self.rows(), self.raw()), ([0, 1, 0], (0, 1, 0)))
        self.set(INSTANT, 0)
        self.assertEqual((self.rows(), self.raw()), ([0, 0, 0], (0, 0, 0)))

    def test_writing_every_row_back_in_any_order_changes_nothing(self):
        """The native exit pass writes every row of the page back."""
        from itertools import permutations
        for state in self.states:
            with self.subTest(state=state):
                self.show(state)
                before = self.card()
                for order in permutations(range(3)):
                    for i in order:
                        self.set(TRAIL_FLAGS[i], state[i])
                    for i in order:  # And through their native rows.
                        self.m.call("Settings_Set", 16, TRAIL_ROWS[i], state[i])
                self.assertEqual(self.card(), before)
                self.assertEqual([self.m.call("Settings_Get", 16, row) for row in TRAIL_ROWS], list(state))

    def test_retired_flags_read_off_and_bad_values_change_nothing(self):
        self.set(VF, 1); self.set(TRANSLUCENT, 1)
        before = self.card()
        for flag in RETIRED_TRAILS:
            self.set(flag, 1)
            self.assertEqual(self.m.call("Settings_Get", 11, flag), 0)
        for flag in TRAIL_FLAGS:
            self.set(flag, 2)
        self.assertEqual(self.card(), before)
        self.assertEqual(self.rows(), [1, 0, 1])

    def test_trail_rows_never_create_the_extension_record(self):
        before = bytes(self.m.cpu.mem_read(self.extension, 92))
        self.assertNotEqual(before[:4], b"TYEX")
        for flag, value in ((VF, 1), (INSTANT, 1), (VF, 0), (INSTANT, 0)):
            self.set(flag, value)
        self.assertEqual(bytes(self.m.cpu.mem_read(self.extension, 92)), before)
        self.set(TRANSLUCENT, 1)
        self.assertEqual(bytes(self.m.cpu.mem_read(self.extension, 4)), b"TYEX")
        self.assertEqual((self.rows(), self.raw()), ([0, 0, 1], (0, 0, 1)))

    def test_rows_survive_a_fresh_service_and_older_builds_read_the_trails_as_opaque(self):
        for state in self.states:
            with self.subTest(state=state):
                self.show(state)
                fresh = Machine()
                fresh.cpu.mem_write(CARD + 0x1AC0, self.card()[:0x7C])
                fresh.put(self.m.record())
                self.assertEqual(self.rows(fresh), list(state))
                self.assertEqual(fresh.call("TestDirty"), 0)
                # A build from before translucent trails has only the core bits.
                self.assertEqual((fresh.read(11, VF), fresh.read(11, INSTANT)), state[:2])

    def test_matches_draw_translucent_trails_fainter(self):
        m = self.m
        m.call("TestTrailInit")
        frames = iter(range(10, 1000))

        def draw(active=1):
            m.call("TestTrailHit", active)
            m.call("TestTrailTick", next(frames))
            return m.call("TestTrailDraw"), m.call("TestTrailAlpha")

        for state, current, history in (((1, 0, 0), 216, 84), ((0, 1, 0), 216, None), ((1, 0, 1), 96, 32),
                                        ((0, 1, 1), 96, None), ((1, 1, 1), 96, 32)):
            with self.subTest(state=state):
                self.show(state)
                self.assertEqual(draw(), (1, current))
                count, alpha = draw(0)  # Gone: only Very Fast leaves a trail.
                self.assertEqual(count, int(history is not None))
                if history: self.assertEqual(alpha, history)
        self.show((0, 0, 1))
        self.assertEqual(draw()[0], 0)  # Translucent alone draws nothing, and local trails are off.

    def test_behind_draws_the_global_trails_from_gx_link_4_before_the_fighters(self):
        """Hitbox Trails Behind draws the global trails on GX link 4's pass 0,
        which the match camera draws before the fighters' link 5, instead of on
        link 5's pass 2 after them; an event's own trails stay where they were."""
        BEHIND = 22  # TM_FLAG_TRAILS_BEHIND.
        m = self.m
        m.call("TestTrailInit")
        self.assertEqual(m.call("TestTrailBehindLink"), 4 * 1000 + 0)  # GX link 4, priority 0.
        frames = iter(range(10, 1000))

        def draw(active=1):
            """Spheres on links 4 and 5 for passes 0, 1 and 2, in the camera's order, and the last alpha."""
            m.call("TestTrailHit", active)
            m.call("TestTrailTick", next(frames))
            counts = [m.call("TestTrailDrawLink", behind, p) for p in (0, 1, 2) for behind in (1, 0)]
            return counts, m.call("TestTrailAlpha")

        ON_TOP, BEHIND_ONLY, NONE = [0, 0, 0, 0, 0, 1], [1, 0, 0, 0, 0, 0], [0] * 6
        self.assertEqual(m.call("Settings_Get", 11, BEHIND), 0)  # Off by default.
        self.show((1, 0, 0))
        self.assertEqual(draw(), (ON_TOP, 216))
        self.set(BEHIND, 1)
        for state, current in (((1, 0, 0), 216), ((0, 1, 0), 216), ((1, 1, 0), 216), ((1, 0, 1), 96), ((0, 1, 1), 96)):
            with self.subTest(state=state):
                self.show(state)
                self.assertEqual(draw(), (BEHIND_ONLY, current))
        self.show((1, 0, 0))
        self.assertEqual(draw()[0], BEHIND_ONLY)
        self.assertEqual(draw(0)[0], BEHIND_ONLY)  # Very Fast's history draws behind too.
        self.assertEqual(m.call("Settings_Get", 11, BEHIND), 1)  # Changing the trail rows keeps it.
        # With no global trail on, an event's own trails draw on top as before.
        self.show((0, 0, 0))
        self.assertEqual(draw()[0], NONE)
        m.call("Trails_Configure", 1, 0)  # Its Hitbox Trails On, Normal.
        self.assertEqual(draw()[0], ON_TOP)
        m.call("Trails_Configure", 0, 0)
        # An event's override replaces the global trails, so it draws on top too.
        self.show((1, 0, 0))
        option = 0x80407000
        m.cpu.mem_write(option, struct.pack(">h", 1))  # Normal.
        m.call("Trails_SetOverride", option)
        self.assertEqual(draw()[0], ON_TOP)
        m.call("Trails_SetOverride", 0)
        self.assertEqual(draw()[0], BEHIND_ONLY)
        self.set(BEHIND, 0)
        self.assertEqual(draw()[0], ON_TOP)


class OSDContextTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine()
        self.context, self.sample = 0x80401000, 0x80401100
        self.m.cpu.mem_write(self.context, bytes(64))

    def tick(self, frame, state=361, attack=1, air=1, shine=1, shield=0, victim=0, hitlag=0, dead=0):
        self.m.cpu.mem_write(self.sample, struct.pack(">8i", state,attack,air,shine,shield,victim,hitlag,dead))
        self.m.call("TestContextStep", self.context, frame, self.sample)

    def hl(self, category):
        return self.m.call("TMOSDContext_Hitlag", self.context, category)

    def test_shine_fastfall_lcancel_freeze_counts_and_episode_retirement(self):
        self.tick(1, state=360, hitlag=1)
        self.tick(1, state=360, hitlag=1)  # Duplicate/frame advance redraw does not add time.
        self.tick(2, state=360, hitlag=1)
        self.tick(3, state=360, hitlag=1)
        self.tick(4, state=361)
        self.assertEqual(self.hl(8), 3)
        self.assertEqual(self.hl(20), 3)
        self.tick(5, state=70, air=0, shine=0)
        self.assertEqual(self.hl(1), 3)
        self.tick(6, state=70, air=0, shine=0, hitlag=1)
        self.assertEqual(self.hl(1), 4)
        self.tick(7, state=14, air=0, shine=0)
        self.assertEqual(self.hl(16), 4)
        self.tick(8, state=25, air=1, shine=0)
        self.assertEqual(self.hl(20), 0)
        self.tick(9, state=360, hitlag=1)
        self.assertEqual(self.hl(8), 1)  # New shine excludes an old contact.
        self.tick(10, state=0, dead=1)
        self.assertEqual(self.hl(20), 0)
        self.tick(11, state=361, hitlag=1)
        self.tick(2, state=361)
        self.assertEqual(self.hl(8), 0)  # Rewind clears transient counters.

    def test_shield_victim_and_other_timing_categories_use_own_episode(self):
        self.tick(1, state=179, air=0, shine=0, shield=1, hitlag=1)
        self.tick(2, state=180, air=0, shine=0, shield=1, hitlag=1)
        self.tick(3, state=178, air=0, shine=0, shield=1)
        self.assertEqual(self.hl(3), 2)
        self.tick(4, state=75, air=1, shine=0, victim=1, hitlag=1)
        self.tick(5, state=76, air=1, shine=0, victim=1, hitlag=1)
        self.tick(6, state=29, air=1, shine=0)
        self.assertEqual(self.hl(28), 2)
        self.tick(7, state=65, attack=2, shine=0, hitlag=1)
        self.tick(8, state=65, attack=2, shine=0, hitlag=1)
        self.assertEqual(self.hl(19), 2)
        self.tick(9, state=44, attack=3, air=0, shine=0)
        self.assertEqual(self.hl(19), 0)

    def test_regular_landing_actual_lag_direct_exits_and_intermediate_wait(self):
        def measure(states, frames, lag=4):
            self.m.cpu.mem_write(self.sample, struct.pack(">6H", *(states + [0] * (6-len(states)))))
            self.m.cpu.mem_write(self.sample+12, struct.pack(">6H", *(frames + [0] * (6-len(frames)))))
            result = self.m.call("TMOSD_WaitFrames", self.sample,self.sample+12,6,lag,self.sample+24,self.sample+28)
            return result, struct.unpack(">2i", self.m.cpu.mem_read(self.sample+24,8))
        self.assertEqual(measure([42,25],[4,20]), (1,(0,0)))  # Ordinary jump landing now qualifies.
        self.assertEqual(measure([42,25],[6,20],6)[0], 1)
        self.assertEqual(measure([42,65],[7,20],4)[0], 4)
        self.assertEqual(measure([14,42,25],[3,4,20])[0], 3)
        self.assertEqual(measure([18,14,70],[1,2,10])[0], 2)
        self.assertEqual(measure([70,65],[20,20])[0], 1)  # Direct aerial lag exit.
        self.assertEqual(measure([43,236],[10,20])[0], 1)  # Direct waveland exit.
        self.assertEqual(measure([42,25],[17,20])[0], 0)  # Retain existing 13-opportunity display policy.

    def test_native_adapter_player_subfighter_lifetimes_freeze_and_wait_source(self):
        m = self.m
        m.init(); m.call("TestCueInit")
        m.call("TestCueKind", 0, 1)
        m.call("TestCueState", 0, 360, 0, 40, 100)
        data = m.call("TestCueData", 0)
        # phys.air_state is not needed for ground-shine episode.
        m.call("TestCueFrozen", 0, 1)
        for frame in range(1,4): m.call("TestContextTick", 0, frame)
        self.assertEqual(m.call("OSDContext_MessageHitlag", 0, 8), 3)
        self.assertEqual(m.call("OSDContext_MessageHitlag", 6, 8), 0)
        m.call("TestCueSpawn", 0, 2, 0)
        self.assertEqual(m.call("OSDContext_MessageHitlag", 0, 8), 0)
        m.call("TestCueFrozen", 0, 0)
        m.call("TestCueState", 0, 44, 0, 40, 100)
        m.cpu.mem_write(data+0x23F8, b"\0\0")
        m.cpu.mem_write(data+0x23FC, struct.pack(">6H",42,25,0,0,0,0))
        m.cpu.mem_write(data+0x2408, struct.pack(">6H",4,20,0,0,0,0))
        m.call("TestCueLanding", 0, 4, 1)
        m.call("TestWaitDisplay", 0)
        self.assertEqual(m.call("TestWaitFrame"), 1)
        self.assertEqual(bytes(m.call("TestWaitLabelChar", i) for i in range(7)), b"Landing")
        self.assertEqual(m.call("OSD_MessageSettings", m.call("TestWaitTag")), 16)
        self.assertEqual(m.call("OSD_MessageLine", m.call("TestWaitTag")), 2)
        self.assertEqual(m.call("OSD_MessageArgument", m.call("TestWaitTag")), 2)
        self.assertEqual(m.call("OSD_MessagePointerFirst", m.call("TestWaitTag")), 1)
        m.call("TestCueState", 0, 70, 0, 40, 100)
        m.call("TestCueMissed", 0, 6)
        m.call("TestCueState", 0, 44, 0, 40, 100)
        m.cpu.mem_write(data+0x23FC, struct.pack(">6H",14,70,65,0,0,0))
        m.cpu.mem_write(data+0x2408, struct.pack(">6H",1,10,20,0,0,0))
        m.call("TestWaitDisplay", 0)
        self.assertEqual(bytes(m.call("TestWaitLabelChar", i) for i in range(8)), b"L-cancel")
        # Up-throw -> Wait -> action belongs to Act OoAttack only.
        m.call("TestWaitClear")
        m.cpu.mem_write(data+0x23FC, struct.pack(">6H",14,221,0,0,0,0))
        m.cpu.mem_write(data+0x2408, struct.pack(">6H",1,30,0,0,0,0))
        m.call("TestWaitDisplay", 0)
        self.assertEqual(m.call("TestWaitFrame"), 0)
        # Ledge getup and roll report through Wait; ledge attack belongs to Act OoAttack.
        for ledge, label in [(254, b"Ledge getup"), (255, b"Ledge getup"), (258, b"Ledge roll"),
                             (259, b"Ledge roll"), (256, None), (257, None)]:
            m.call("TestWaitClear")
            m.cpu.mem_write(data+0x23FC, struct.pack(">6H",14,ledge,0,0,0,0))
            m.cpu.mem_write(data+0x2408, struct.pack(">6H",2,30,0,0,0,0))
            m.call("TestWaitDisplay", 0)
            self.assertEqual(m.call("TestWaitFrame"), 2 if label else 0)
            if label:
                self.assertEqual(bytes(m.call("TestWaitLabelChar", i) for i in range(len(label) + 1)), label + b"\0")
        m.call("ActionCues_Clear")
        self.assertEqual(m.call("OSDContext_MessageHitlag", 0, 8), 0)


FTILT, JAB1, JAB2, THROWF, WAIT, WALK, KNEEBEND, DAMAGE = 53, 44, 45, 219, 14, 15, 24, 75
CATCH, CATCHPULL, CATCHDASH, DASH, ATTACKDASH = 212, 213, 214, 20, 50

class AttackEpisodeTests(unittest.TestCase):
    """Act OoAttack counts native IASA calls that could have accepted an action."""
    def setUp(self):
        self.m=Machine(); self.episode=0x80403000
        self.m.cpu.mem_write(self.episode,bytes(36))

    def tick(self,state,instance=0,hitlag=0,dead=0):
        self.m.call("TMAttack_Tick",self.episode,state,instance,hitlag,dead)

    def act(self,frame,before,actionable,after,frozen=0,instance=0,after_instance=None):
        self.m.call("TMAttack_Before",self.episode,frame,before,instance,actionable,frozen)
        return self.m.call("TMAttack_After",self.episode,frame,after,
                           instance if after_instance is None else after_instance,frozen)

    def fields(self):  # state, active, instance, hitlag, opportunity
        return struct.unpack(">5I",self.m.cpu.mem_read(self.episode,20))

    def test_iasa_interrupt_counts_actionable_frames_once(self):
        for frame in range(1,4):
            self.tick(FTILT);self.assertEqual(self.act(frame,FTILT,0,FTILT),0)
        self.tick(FTILT);self.assertEqual(self.act(4,FTILT,1,FTILT),0)  # First actionable frame missed.
        self.tick(FTILT);self.assertEqual(self.act(5,FTILT,1,KNEEBEND),2)
        self.assertEqual(self.act(5,FTILT,1,KNEEBEND),0)  # No duplicate on the same update.
        self.assertEqual(self.fields()[1],0)
        self.m.cpu.mem_write(self.episode,bytes(36))
        self.tick(FTILT);self.assertEqual(self.act(1,FTILT,1,KNEEBEND),1)

    def test_wait_and_buffered_walk_after_animation_end_count_until_the_action(self):
        self.tick(FTILT);self.act(1,FTILT,0,FTILT)
        self.tick(WAIT);self.assertEqual(self.act(2,WAIT,0,WAIT),0)
        self.tick(WAIT);self.assertEqual(self.act(3,WAIT,0,WALK),0)  # Walk is not yet the action.
        self.tick(WALK);self.assertEqual(self.act(4,WALK,0,KNEEBEND),3)

    def test_throws_report_once_through_wait_or_iasa(self):
        UTHROW = THROWF + 2  # Fox's up-throw ends in Wait.
        for frame in (1,2): self.tick(UTHROW);self.act(frame,UTHROW,0,UTHROW)
        self.tick(WAIT);self.assertEqual(self.act(3,WAIT,0,WAIT),0)
        self.tick(WAIT);self.assertEqual(self.act(4,WAIT,0,KNEEBEND),2)
        self.assertEqual(self.fields()[1],0)
        self.tick(KNEEBEND);self.assertEqual(self.act(5,KNEEBEND,0,24),0)  # Never a second report.
        self.tick(THROWF,1);self.assertEqual(self.act(6,THROWF,1,KNEEBEND,0,1),1)

    def test_ledge_attack_reports_through_wait_at_both_percents(self):
        for ledge in (256, 257):
            self.m.cpu.mem_write(self.episode,bytes(36))
            self.assertEqual(self.m.call("TMAttack_Tracked",ledge),1)
            for frame in (1,2): self.tick(ledge);self.act(frame,ledge,0,ledge)
            self.tick(WAIT);self.assertEqual(self.act(3,WAIT,0,WAIT),0)
            self.tick(WAIT);self.assertEqual(self.act(4,WAIT,0,KNEEBEND),2)
            self.assertEqual(self.fields()[1],0)

    def test_missed_grabs_report_through_wait_and_a_caught_grab_reports_nothing(self):
        for grab in (CATCH, CATCHDASH):
            self.m.cpu.mem_write(self.episode,bytes(36))
            self.assertEqual(self.m.call("TMAttack_Tracked",grab),1)
            self.assertEqual(self.m.call("TMAttack_Grab",grab),1)
            for frame in (1,2): self.tick(grab);self.act(frame,grab,0,grab)
            self.tick(WAIT);self.assertEqual(self.act(3,WAIT,0,WAIT),0)
            self.tick(WAIT);self.assertEqual(self.act(4,WAIT,0,KNEEBEND),2)
            self.assertEqual(self.fields()[1],0)
        for state in (CATCHPULL, CATCHPULL + 2, THROWF):  # CatchPull, CatchDashPull, Fthrow.
            self.assertEqual(self.m.call("TMAttack_Grab",state),0)
        self.m.cpu.mem_write(self.episode,bytes(36))
        self.tick(CATCH);self.act(1,CATCH,0,CATCHPULL)
        self.tick(CATCHPULL);self.assertEqual(self.act(2,CATCHPULL,0,CATCHPULL + 3),0)
        self.assertEqual(self.fields()[1],0)

    def test_being_hit_or_waiting_past_the_window_reports_nothing(self):
        self.tick(FTILT);self.act(1,FTILT,0,DAMAGE)
        self.tick(DAMAGE);self.assertEqual(self.act(2,DAMAGE,0,KNEEBEND),0)
        for limit,expected in ((13,13),(14,0)):
            self.m.cpu.mem_write(self.episode,bytes(36));self.tick(FTILT)
            for frame in range(1,limit):self.assertEqual(self.act(frame,FTILT,1,FTILT),0)
            self.assertEqual(self.act(limit,FTILT,1,KNEEBEND),expected)

    def test_hitlag_is_kept_for_the_attack_and_frozen_updates_are_not_opportunities(self):
        for frame in range(1,4):
            self.tick(FTILT,0,1);self.assertEqual(self.act(frame,FTILT,1,FTILT,1),0)
        self.assertEqual(self.fields()[3:5],(3,0))
        self.tick(FTILT);self.assertEqual(self.act(4,FTILT,1,KNEEBEND),1)
        self.assertEqual(self.fields()[3],3)
        self.tick(FTILT,0,0,1);self.assertEqual(self.fields(),(0,0,0,0,0))  # Death clears.

    def test_attack_out_of_attack_reports_and_starts_a_new_episode(self):
        self.tick(JAB1,1);self.assertEqual(self.act(1,JAB1,1,JAB2,0,1,2),1)
        self.tick(JAB2,2);self.assertEqual(self.fields(),(JAB2,1,2,0,0))
        self.assertEqual(self.act(2,JAB2,0,JAB2,0,2),0)
        self.tick(FTILT,3);self.act(3,FTILT,1,FTILT,0,3)
        self.assertEqual(self.act(4,FTILT,1,FTILT,0,3,4),2)  # Same attack, new instance.

    def test_native_adapter_reports_title_label_and_timing_colors(self):
        m=self.m;m.init();m.call("TestCueInit");m.call("TestCueKind",0,2)
        def frame(f,state,iasa,after,frozen=0):
            m.call("TestCueState",0,state,f,40,100);m.call("TestCueIASA",0,iasa)
            m.call("TestCueFrozen",0,frozen);m.call("TestContextTick",0,f)
            m.call("TestShineBefore",0)
            m.call("TestCueState",0,after,f,40,100);m.call("TestShineAfter",0)
        def run(start,hitlag=0):
            m.call("TestWaitClear");m.call("TestCueInstance",0,start)
            for f in range(start,start+hitlag):frame(f,FTILT,0,FTILT,1)
            f=start+hitlag
            frame(f,FTILT,0,FTILT);frame(f+1,FTILT,1,FTILT);frame(f+2,FTILT,1,KNEEBEND)
        run(1)
        self.assertEqual(m.call("TestWaitFrame"),0)  # New OSDs default Off.
        m.call("Settings_Set",14,27,1)
        run(10)
        self.assertEqual(m.call("TestWaitFrame"),2)
        self.assertEqual("".join(chr(m.call("TestWaitLabelChar",i)) for i in range(5)),"Ftilt")
        self.assertEqual(m.call("OSD_MessageSettings",m.call("TestWaitTag")),27)
        self.assertEqual(m.call("TestStyleColor",0),0xFFFFFFFF)
        self.assertEqual(m.call("TestStyleColor",2),0x8DFF6EFF)  # 2f is green.
        run(20,4)
        text,colors,_=styled_ascii(m,2)
        self.assertEqual(text,"4hl->2f")
        self.assertEqual(colors[-1][1],0x8DFF6EFF)
        # Ledge attack: not actionable until Wait, so the first Wait frame is 1f.
        m.call("TestWaitClear")
        for f,state,after in [(30,257,257),(31,257,WAIT),(32,WAIT,KNEEBEND)]:
            m.call("TestCueState",0,state,f,40,100);m.call("TestCueIASA",0,0)
            m.call("TestCueFrozen",0,0);m.call("TestContextTick",0,f)
            m.call("TestShineBefore",0)
            m.call("TestCueState",0,after,f,40,100);m.call("TestShineAfter",0)
        self.assertEqual(m.call("TestWaitFrame"),1)
        self.assertEqual("".join(chr(m.call("TestWaitLabelChar",i)) for i in range(12)),"Ledge attack")

    def test_native_adapter_labels_missed_grabs_and_counts_from_their_wait(self):
        m=self.m;m.init();m.call("TestCueInit");m.call("TestCueKind",0,2)
        m.call("Settings_Set",14,27,1)
        def frame(f,state,after,iasa=0):
            m.call("TestCueState",0,state,f,40,100);m.call("TestCueIASA",0,iasa)
            m.call("TestCueFrozen",0,0);m.call("TestContextTick",0,f)
            m.call("TestShineBefore",0)
            m.call("TestCueState",0,after,f,40,100);m.call("TestShineAfter",0)
        # A boost grab is a running grab entered from dash attack; a running grab from a dash
        # or run is the same state, and so is a shield grab during a run's shield.
        for start,grab,before,label in [(10,CATCH,WAIT,"Grab"),(20,CATCHDASH,DASH,"Running grab"),
                                        (30,CATCHDASH,ATTACKDASH,"Boost grab")]:
            m.call("TestWaitClear");m.call("TestCuePrevious",0,before)
            # A dash attack's leftover IASA bit can't make the grab actionable: its IASA is empty.
            frame(start,grab,grab,1);frame(start+1,grab,WAIT,1)
            m.call("TestCuePrevious",0,grab)
            frame(start+2,WAIT,WAIT);self.assertEqual(m.call("TestWaitFrame"),0)
            frame(start+3,WAIT,KNEEBEND)
            self.assertEqual(m.call("TestWaitFrame"),2)
            self.assertEqual("".join(chr(m.call("TestWaitLabelChar",i)) for i in range(len(label)+1)),label+"\0")
            self.assertEqual(m.call("OSD_MessageSettings",m.call("TestWaitTag")),27)
        # Out of the first Wait frame is 1f.
        m.call("TestWaitClear");m.call("TestCuePrevious",0,DASH)
        frame(40,CATCHDASH,CATCHDASH);frame(41,CATCHDASH,WAIT)
        m.call("TestCuePrevious",0,CATCHDASH);frame(42,WAIT,KNEEBEND)
        self.assertEqual(m.call("TestWaitFrame"),1)
        # A grab that catches reports nothing.
        m.call("TestWaitClear");m.call("TestCuePrevious",0,WAIT)
        frame(50,CATCH,CATCHPULL);frame(51,CATCHPULL,CATCHPULL);frame(52,CATCHPULL+3,CATCHPULL+3)
        self.assertEqual(m.call("TestWaitFrame"),0)


LANDING, LANDINGAIRN, FALL, JUMPF, JUMPAERIALF, PASS = 42, 70, 29, 25, 27, 244
GUARD, GUARDSETOFF, DAMAGEFALL, CLIFFWAIT = 179, 181, 38, 253

class NoActionTests(unittest.TestCase):
    """Act Oo attempts with no result show "--" after TM_NO_ACTION_FRAMES (20)."""
    def setUp(self):
        self.m=Machine(); self.wait=0x80404000
        self.m.cpu.mem_write(self.wait,bytes(12))

    def tick(self,frozen=0,dead=0):
        return self.m.call("TMNoAction_Tick",self.wait,frozen,dead)

    def test_runs_out_once_after_twenty_unfrozen_updates(self):
        self.assertEqual(self.tick(),0)  # Nothing pending.
        self.m.call("TMNoAction_Start",self.wait,0,0)
        self.assertEqual([self.tick() for _ in range(19)],[0]*19)
        self.assertEqual(self.tick(frozen=1),0)  # Hitlag does not count.
        self.assertEqual(self.tick(),1);self.assertEqual(self.tick(),0)

    def test_result_landing_lag_and_death(self):
        m=self.m
        m.call("TMNoAction_Start",self.wait,0,0)
        for _ in range(5): self.tick()
        m.call("TMNoAction_Result",self.wait)
        self.assertEqual(sum(self.tick() for _ in range(40)),0)
        m.call("TMNoAction_Start",self.wait,4,0)  # Four frames of landing lag come first.
        self.assertEqual([self.tick() for _ in range(23)],[0]*23);self.assertEqual(self.tick(),1)
        m.call("TMNoAction_Start",self.wait,0,0);self.tick()
        self.assertEqual(self.tick(dead=1),0)
        self.assertEqual(sum(self.tick() for _ in range(40)),0)

    def game(self,ids,mode=1):
        m=self.m;m.init();m.call("TestCueInit")
        for id in (3,16,18,28): m.write(14,id,6 if id in ids else 0)
        m.call("Settings_Set",14,27,6 if 27 in ids else 0)  # Act OoAttack's color lives in the extension.
        m.call("Settings_Set",21,0,mode);m.call("TestWaitClear")
        self.frame=0

    def step(self,state,count=1,slot=0,attack=False):
        """Return the update (1-based, within this call) that showed a message; 0 = none."""
        shown=0
        for i in range(count):
            self.frame+=1;m=self.m
            m.call("TestCueState",slot,state,self.frame,40,100);m.call("TestContextTick",slot,self.frame)
            if attack: m.call("TestShineBefore",slot);m.call("TestShineAfter",slot)
            if not shown and m.call("TestWaitTag"): shown=i+1
        return shown

    def blank(self,id,kind,rows,label=None):
        m=self.m;tag=m.call("TestWaitTag")
        self.assertEqual((m.call("OSD_MessageSettings",tag),m.call("OSD_MessageKind",tag)),(id,kind))
        self.assertEqual(m.call("TestStyleBlank"),1)
        text,_,raw=styled_ascii(m,rows-1)
        self.assertEqual(text,"--");self.assertIn(b"\x1bB4BECDFF--",raw)
        if label: self.assertEqual(bytes(m.call("TestWaitLabelChar",i) for i in range(len(label)+1)),label+b"\0")
        m.call("TestWaitClear")

    def test_act_oowait_blanks_twenty_frames_after_wait_or_landing_lag(self):
        m=self.m;self.game([16])
        self.step(LANDINGAIRN,3)  # The first update only observes.
        m.call("TestCuePrevious",0,LANDINGAIRN)
        self.assertEqual(self.step(WAIT,20),20)
        self.blank(16,5,3,b"Missed L-cancel")
        self.assertEqual(self.step(WAIT,40),0)  # Once per attempt.
        m.call("TestCueLanding",0,4,1);m.call("TestCuePrevious",0,FALL)
        self.assertEqual(self.step(LANDING,24),24)  # Landing lag, then 20 actionable frames.
        self.blank(16,5,3,b"Landing")
        m.call("TestCuePrevious",0,WALK);self.step(WALK);self.assertEqual(self.step(WAIT,40),0)  # No source.

    def test_a_result_cancels_and_recent_retires_the_old_popup_instead(self):
        m=self.m;self.game([16])
        self.step(LANDINGAIRN);m.call("TestCuePrevious",0,LANDINGAIRN);self.step(WAIT,5)
        m.call("OSDContext_Result",0,16);self.assertEqual(self.step(WAIT,40),0)
        self.game([16],mode=0)
        self.step(LANDINGAIRN);m.call("TestCuePrevious",0,LANDINGAIRN);self.step(WAIT,20)
        self.assertEqual(m.call("TestWaitTag"),0);self.assertEqual(m.call("TestRetired"),16)
        self.game([])  # Off: nothing at all.
        self.step(LANDINGAIRN);m.call("TestCuePrevious",0,LANDINGAIRN);self.step(WAIT,30)
        self.assertEqual((m.call("TestWaitTag"),m.call("TestRetired")),(0,0xFFFFFFFF))
        self.game([16])  # Nana never reports.
        self.step(LANDINGAIRN,slot=1);m.call("TestCuePrevious",1,LANDINGAIRN)
        self.assertEqual(self.step(WAIT,30,slot=1),0)

    def test_act_oos_and_oohitstun_start_when_stun_ends(self):
        m=self.m;self.game([3,28])
        self.step(GUARDSETOFF,4);self.assertEqual(self.step(GUARD,20),20)
        self.blank(3,3,2)
        m.call("TestCueHitstun",0,1);self.step(DAMAGE,5)
        m.call("TestCueHitstun",0,0);self.assertEqual(self.step(DAMAGE,20),20)
        self.blank(28,5,2)
        m.call("TestCueHitstun",0,1);self.step(DAMAGE,3)
        m.call("TestCueHitstun",0,0);self.assertEqual(self.step(WAIT,30),0)  # Hitstun ended outside a damage state.

    def test_act_oojump_blanks_once_per_jump_drop_or_ledge_drop(self):
        m=self.m;self.game([18])
        self.step(KNEEBEND,3);self.assertEqual(self.step(JUMPF,20),20)
        self.blank(18,18,2)
        m.call("TestCuePrevious",0,JUMPF);self.assertEqual(self.step(FALL,40),0)  # A jump's own fall.
        m.call("TestCuePrevious",0,FALL);self.assertEqual(self.step(JUMPAERIALF,20),20)
        self.blank(18,18,2)
        self.step(WAIT,3);self.assertEqual(self.step(PASS,20),20);self.blank(18,18,2)
        m.call("TestCuePrevious",0,PASS);self.assertEqual(self.step(FALL,40),0)
        self.step(CLIFFWAIT,3);m.call("TestCuePrevious",0,CLIFFWAIT)
        self.assertEqual(self.step(FALL,20),20);self.blank(18,18,2)

    def test_act_ooattack_starts_on_the_first_actionable_update(self):
        m=self.m;self.game([27])
        self.step(FTILT,3,attack=True)
        self.assertEqual(self.step(WAIT,21,attack=True),21)  # Wait 1 is opportunity 1.
        self.blank(27,27,3,b"Ftilt")


class ShineEpisodeTests(unittest.TestCase):
    def setUp(self):
        self.m=Machine(); self.episode=0x80402000
        self.m.cpu.mem_write(self.episode,bytes(60))

    def tick(self,frame,state,hitlag=0,dead=0):
        self.m.call("TMShine_Tick",self.episode,frame,state,hitlag,dead)

    def act(self,frame,before,after,frozen=0,jump_available=1):
        self.m.call("TMShine_Before",self.episode,frame,before,frozen,jump_available)
        return self.m.call("TMShine_After",self.episode,frame,after,frozen)

    def fields(self):
        return struct.unpack(">12I",self.m.cpu.mem_read(self.episode,48))

    def test_jump_without_turn_uses_actual_loop_opportunities(self):
        self.tick(1,360);self.assertEqual(self.act(1,360,360),0)
        self.tick(2,361);self.assertEqual(self.act(2,361,361),0)
        self.tick(3,361);self.assertEqual(self.act(3,361,24),1)
        self.assertEqual(self.fields()[4:8],(2,0,0,1))
        self.assertEqual(self.act(3,361,24),0)  # No duplicate message on the same update.

    def test_timeout_at_fifteen_and_boundary_jump_or_second_turn_wins(self):
        for frame in range(1,15):self.tick(frame,361);self.assertEqual(self.act(frame,361,361),0)
        self.tick(15,361);self.assertEqual(self.act(15,361,361),3)
        self.assertEqual(self.act(15,361,361),0)
        self.m.cpu.mem_write(self.episode,bytes(60))
        for frame in range(1,15):self.tick(frame,361);self.act(frame,361,361)
        self.tick(15,361);self.assertEqual(self.act(15,361,24),1)
        self.m.cpu.mem_write(self.episode,bytes(60))
        self.tick(1,361);self.act(1,361,364)
        for frame in (2,3):self.tick(frame,364);self.act(frame,364,364)
        for frame in range(4,17):self.tick(frame,361);self.act(frame,361,361)
        self.tick(17,361);self.assertEqual(self.act(17,361,364),2)

    def test_timeout_pauses_for_hitlag_turn_and_reflection_recovery(self):
        self.tick(1,361);self.act(1,361,364)
        for frame in range(2,20):self.tick(frame,364,1);self.assertEqual(self.act(frame,364,364,1),0)
        for frame in range(20,34):self.tick(frame,361);result=self.act(frame,361,361)
        self.assertEqual(result,3)
        self.m.cpu.mem_write(self.episode,bytes(60))
        self.tick(1,361);self.act(1,361,362)
        for frame in range(2,20):self.tick(frame,362);self.assertEqual(self.act(frame,362,362),0)
        self.tick(20,361);self.assertEqual(self.act(20,361,24),1)

    def test_release_still_reports_failure_and_new_shine_cancels_pending_deadline(self):
        self.tick(1,361);self.act(1,361,363)
        for frame in range(2,15):self.tick(frame,14);self.assertEqual(self.act(frame,14,14),0)
        self.tick(15,14);self.assertEqual(self.act(15,14,14),3)
        self.tick(16,360);self.act(16,360,360)
        self.tick(17,361);self.assertEqual(self.act(17,361,24),1)

    def test_native_timeout_emits_red_fail_once_with_context(self):
        m=self.m;m.init();m.call("TestCueInit");m.write(14,8,6);m.call("TestCueKind",0,1)
        for frame in range(1,16):
            m.call("TestCueState",0,361,frame,40,100);m.call("TestContextTick",0,frame)
            m.call("TestShineBefore",0);m.call("TestShineAfter",0)
        m.call("TestStyleFormat",0,0,-15)
        text,_,raw=styled_ascii(m,1)
        self.assertEqual(text,"FAIL");self.assertIn(b"\x1bFFA2BAFFFAIL",raw)
        m.native_width(m.native_text(raw))
        m.call("TestWaitClear");m.call("TestContextTick",0,16);m.call("TestShineBefore",0);m.call("TestShineAfter",0)
        self.assertEqual(m.call("TestWaitFrame"),0)

    def test_startup_hitlag_first_turn_and_two_blocked_turn_updates(self):
        for frame in range(1,4):
            self.tick(frame,365,1);self.assertEqual(self.act(frame,365,365,1),0)
        self.tick(4,366);self.assertEqual(self.act(4,366,369),0)
        self.assertEqual(self.fields()[3:8],(3,1,1,1,0))
        for frame in [5,6]:
            self.tick(frame,369);self.assertEqual(self.act(frame,369,369),0)
            self.assertEqual(self.fields()[4],1)  # Native turn recovery is not added to delay.
        self.tick(7,366);self.assertEqual(self.act(7,366,27),1)
        self.assertEqual(self.fields()[3:8],(3,1,1,1,1))  # 3hl->1trn->1f.

    def test_second_turn_completes_once_and_keeps_separate_timing(self):
        self.tick(1,361);self.assertEqual(self.act(1,361,361),0)
        self.tick(2,361);self.assertEqual(self.act(2,361,364),0)  # First turn at 2trn.
        self.tick(3,364);self.assertEqual(self.act(3,364,364),0)
        self.tick(4,361);self.assertEqual(self.act(4,361,361),0)
        self.tick(5,361);self.assertEqual(self.act(5,361,364),2)  # Second turn at 2trn.
        self.assertEqual(self.fields()[4:8],(2,2,2,1))
        self.tick(6,361);self.assertEqual(self.act(6,361,24),0)
        self.tick(7,360);self.assertEqual(self.act(7,360,360),0)  # A new shine resets the verdict.
        self.tick(8,361);self.assertEqual(self.act(8,361,24),1)
        self.assertEqual(self.fields()[4:8],(1,0,0,1))

    def test_release_failed_jump_duplicate_frame_and_ground_air_transfer(self):
        self.tick(1,361);self.assertEqual(self.act(1,361,361),0)
        self.assertEqual(self.act(1,361,361),0)
        self.assertEqual(self.fields()[4],1)
        self.tick(2,366);self.assertEqual(self.act(2,366,366),0)
        self.assertEqual(self.fields()[4],2)
        self.tick(3,366);self.assertEqual(self.act(3,366,368),0)  # B release emits no Jump OSD.
        self.tick(4,368);self.assertEqual(self.act(4,368,27),0)  # Jump during end is not a shine cancel.
        self.tick(5,29);self.assertEqual(self.fields()[3:8],(0,3,0,0,0))  # Pending release retains failure context.

    def test_no_air_jump_left_does_not_become_late_jump_time_after_landing(self):
        for frame in range(1,5):
            self.tick(frame,366);self.assertEqual(self.act(frame,366,366,0,0),0)
        self.tick(5,361);self.assertEqual(self.act(5,361,24),1)
        self.assertEqual(self.fields()[4],5)  # Turning was available throughout the loop.
        self.assertEqual(struct.unpack(">I",self.m.cpu.mem_read(self.episode+48,4))[0],1)

    def test_turn_hitlag_and_native_loop_resumption_after_any_blocked_duration(self):
        self.tick(1,361);self.assertEqual(self.act(1,361,364),0)
        for frame in range(2,5): self.tick(frame,364,1);self.act(frame,364,364,1)
        self.tick(5,361);self.assertEqual(self.act(5,361,361),0)
        self.tick(6,361);self.assertEqual(self.act(6,361,24),1)
        self.assertEqual(self.fields()[3:6],(3,2,1))
        self.tick(2,361);self.assertEqual(self.fields()[3:8],(0,0,0,0,0))  # Rewind clears.
        self.tick(3,361,0,1);self.assertEqual(self.fields()[3:8],(0,0,0,0,0))

    def test_native_adapter_observes_turn_and_jump_after_iasa_for_fox_and_falco(self):
        for kind in [1,22]:
            m=Machine();m.init();m.call("TestCueInit");m.write(14,8,1)
            m.call("TestCueKind",0,kind);m.call("TestWaitClear")
            def before(frame,state,frozen=0):
                m.call("TestCueState",0,state,0,40,100);m.call("TestCueFrozen",0,frozen)
                m.call("TestContextTick",0,frame);m.call("TestShineBefore",0)
            def after(state):
                m.call("TestCueState",0,state,0,40,100);m.call("TestShineAfter",0)
            for frame in range(1,4): before(frame,360,1);after(360)
            before(4,361);after(364)
            self.assertEqual(m.call("TestWaitFrame"),0)  # A turn is no longer an Act OoShine result.
            before(5,364);after(364)
            before(6,361);after(24)
            self.assertEqual(m.call("TestWaitFrame"),1)
            text,colors,raw=styled_ascii(m,1)
            self.assertEqual(text,"3hl->1trn->1f")
            self.assertEqual(colors[5][1],0x00FFFFFF)
            self.assertEqual(colors[-1][1],0x00FFFFFF)
            m.native_text(raw)
            m.call("ActionCues_Clear");m.call("TestWaitClear")
            before(7,360);after(360)
            before(8,361);after(364)
            before(9,364);after(364)
            before(10,361);after(364)
            text,colors,raw=styled_ascii(m,1)
            self.assertEqual(text,"1trn->1trn")
            self.assertEqual(colors[0][1],0x00FFFFFF)
            self.assertEqual(colors[-1][1],0xFFA2BAFF)
            m.call("TestWaitClear")
            before(11,361);after(24)
            self.assertEqual(m.call("TestWaitFrame"),0)  # The two-turn result was terminal.


class OSDStyleTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine()

    def test_arrow_conversion_and_width_shrink_only_the_arrow_pair(self):
        m=self.m
        plain=b'\x0b\x20\xfc\x21\0'
        small=m.native_text(b'->')
        self.assertEqual(small,b'\x0e\xff\xff\xff\xff'+plain+b'\x0f')
        before=m.native_width(plain)[0];after=m.native_width(small)[0]
        self.assertAlmostEqual(after,before*0.75,places=5)
        # A nested arrow restores the enclosing row scale before the next glyph.
        tail=m.native_text(b'1f')
        self.assertAlmostEqual(m.native_width(small+tail)[0],after+m.native_width(tail)[0],places=5)
        outer=b'\x0e\x02\x33\x02\x33'
        self.assertAlmostEqual(m.native_width(outer+small+tail+b'\x0f')[0],
                               (after+m.native_width(tail)[0])*(563/256),places=4)
        self.assertNotIn(b'\xff\xff\xff\xff',m.native_text(b'- > > -'))
        self.assertEqual(m.native_text(b'>'),b'\x21\0')
        # Conversion of multiple adjacent and colored arrows stays balanced.
        self.assertEqual(m.native_text(b'->->').count(b'\x0e'),2)
        m.native_rewrite_rows([b'Jump Out Of Shine',b'1f',b'Landing'],
            [(1,b'\x1BFFFFFFFF2hl->\x1B00FFFFFF1trn->\x1BFFA2BAFFFAIL'),
             (1,b'1f'),(1,b'\x1BFFF000FF3trn->\x1BFFA2BAFF1trn')]*5)

    def test_relative_arrow_draw_hook_matches_width_and_restores_row_scale(self):
        m=self.m;stream,text,stack=0x80403400,0x80403600,0x80403800
        m.cpu.mem_write(stream,b'\x0e\xff\xff\xff\xff')
        m.cpu.mem_write(text,bytes(0xA4))
        m.cpu.mem_write(text+0x68,struct.pack('>IHH',stack,0,64))
        m.symbols['NativeScalePush']=0x803A7684;m.symbols['NativeScalePop']=0x803A7F0C
        start=m.install_hook(0x803A8DB8,0x80483000)
        saved_r2=m.cpu.reg_read(gpr(2));m.cpu.reg_write(gpr(2),0x804DF9E0)
        try:
            for x,y in [(1.0,1.0),(2.2,2.2),(0.72,1.05)]:
                m.cpu.mem_write(text+0x80,struct.pack('>2f',x,y))
                m.call('NativeScalePush',text,stream,3)
                m.cpu.reg_write(gpr(30),stream);m.cpu.reg_write(gpr(31),text)
                m.cpu.reg_write(reg.UC_PPC_REG_LR,STOP)
                m.cpu.emu_start(start,0x803A937C,count=1000)
                actual=struct.unpack('>2f',m.cpu.mem_read(text+0x80,8))
                self.assertAlmostEqual(actual[0],x*0.75,places=5)
                self.assertAlmostEqual(actual[1],y*0.75,places=5)
                self.assertEqual(m.cpu.reg_read(gpr(30)),stream+4)
                self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_LR),STOP)
                m.call('NativeScalePop',text,3)
                restored=struct.unpack('>2f',m.cpu.mem_read(text+0x80,8))
                # Native scale-stack format quantizes stored values to 1/256.
                self.assertAlmostEqual(restored[0],int(x*256)/256,places=5)
                self.assertAlmostEqual(restored[1],int(y*256)/256,places=5)
        finally:m.cpu.reg_write(gpr(2),saved_r2)

    def test_jc_shine_ignores_post_shine_hitlag_but_jump_out_keeps_it(self):
        m=self.m
        for kind,expected in [(64,'2f'),(8,'3hl->2f')]:
            m.call('TestStyleInit',8,2,1,1);m.call('TestStyleKind',kind)
            m.call('TestStyleFormat',3,0,-15)
            text,colors,raw=styled_ascii(m,1)
            self.assertEqual(text,expected)
            m.native_rewrite_rows([b'JC Shine' if kind==64 else b'Jump Out Of Shine',b'1f'],[(1,raw)])
        # Snapshot exclusion is at creation, not just a layout-specific redraw.
        source=(ROOT/'src/events.c').read_text()
        self.assertIn('msg_data->timing_frame >= 0 && msg_data->kind != 64',source)

    def test_real_native_setter_replaces_colored_rows_without_orphaned_color_bytes(self):
        original=[b"Jump Out Of Shine",b"4f",b"Landing"]
        first=b"\x1BFFFFFFFF3hl->\x1BFFA2BAFF4f"
        second=b"\x1BFFFFFFFF3hl->\x1B00FFFFFF1trn->\x1B8DFF6EFF2f"
        # The old length iterator stops at the first inline RGB command. Its
        # next rewrite overwrites that opcode but leaves color bytes as glyphs.
        with self.assertRaises(AssertionError):
            Machine().native_rewrite_rows(original,[(1,first),(1,second)],patch_iterator=False)
        for sources,index in [(original,1),([b"Wavedash 1f",b"Angle: 20.0",b"Short Hop: 1f"],0)]:
            updates=[(index,first),(index,second),(index,b"\x1B00FFFFFF1f"),
                     (index,b"\x1BFFF000FF3trn->\x1BFFA2BAFF1trn"),(index,b"1f")]*4
            Machine().native_rewrite_rows(sources,updates)

    def test_inline_color_rgb_payload_survives_native_width_and_subtext_parsers(self):
        m=self.m
        # Cover zero bytes, 0xFF alpha in source, bright colors and all affected
        # layouts; verify actual text traversal rather than only conversion.
        rows=[]
        for source in [b"Wavedash \x1B00FFFFFF1f",b"\x1BFFFFFFFF3hl->\x1B00FFFFFF1f",
                       b"\x1BFFFFFFFF3hl->\x1BFFF000FF3trn->\x1BFFA2BAFF1trn",
                       b"\x1B8DFF6EFF2f/7f",b"\x1B000000FF1f"]:
            encoded=m.native_text(source)
            width,height=m.native_width(encoded)
            self.assertGreater(width,0)
            self.assertLess(width,500)
            self.assertGreaterEqual(height,0)
            self.assertLessEqual(height,32)
            rows.append(encoded)
        m.native_subtexts([rows[0],m.native_text(b"Angle: 20.0"),m.native_text(b"Short Hop: 1f")])
        m.native_subtexts([m.native_text(b"Act OoWait"),m.native_text(b"Landing"),rows[1]])
        m.native_subtexts([m.native_text(b"Jump Out Of Shine"),rows[2]])
        color_only=m.native_text(b"\x1B00FFFFFF")
        self.assertEqual(color_only,b"\x0c\x00\xff\xff")
        # The previous 4-byte payload leaves alpha interpreted as a glyph and
        # fails at the native text-width parser, exactly the regression fixed.
        old=b"\x0c\xff\xff\xff\xff"+m.native_text(b"1f")
        with self.assertRaises(UcError): m.native_width(old)

    def test_wavedash_top_row_is_normal_size_and_a_single_centered_row(self):
        m = self.m; m.init(); m.write(14,0,1)
        for hitlag in [0,3]:
            m.call("TestStyleInit",0,2,0,1);m.call("TestStyleFormat",hitlag,1,-30)
            text,colors,raw=styled_ascii(m,0)
            self.assertEqual(text,"Wavedash "+("3hl->" if hitlag else "")+"2f")
            self.assertEqual(m.call("TestStyleScale100",0),100)
            self.assertEqual(m.call("TestStyleX",0),0)
            self.assertEqual(m.call("TestStyleY",0),0xFFFFFFE2)
            self.assertEqual(m.call("TestStyleTimingLine"),0)
            self.assertEqual(m.call("TestStylePrefix"),0xFFFFFFFF)
            self.assertEqual(colors[-1][1],0x8DFF6EFF)
            self.assertEqual(m.call("TestStyleEncoded"),1)
            m.native_text(raw)  # Exercise the actual emitted converter hook, not a mock.

    def test_stick_diagram_intersects_octagon_and_preserves_every_quadrant(self):
        m = self.m
        for x,y in [(1,0),(0,1),(-1,0),(0,-1),(1,1),(-1,1),(-1,-1),(1,-1),
                    (95,-29),(-95,-29),(95,29),(-95,29),(0,0)]:
            def signed(value): return value if value < 0x80000000 else value - 0x100000000
            tx,ty = [signed(m.call("TestStickTip",x,y,axis))/10000 for axis in (0,1)]
            if x == y == 0:
                self.assertEqual((tx,ty),(0,0)); continue
            self.assertAlmostEqual(max(abs(tx)+.41421356237*abs(ty),
                                       abs(ty)+.41421356237*abs(tx)),1,places=3)
            self.assertAlmostEqual(tx*y,ty*x,delta=.02)
            self.assertGreaterEqual(tx*x,0); self.assertGreaterEqual(ty*y,0)

    def test_wavedash_symbol_uses_angle_row_and_hides_with_osd(self):
        m = self.m; m.init(); m.write(14,0,1)
        for lines,row_y in [(2,15),(3,0)]:
            m.call("TestStyleInit",0,1,0,1)
            m.call("TestStyleStick",lines,0)
            m.call("TestStyleDraw")
            self.assertEqual(m.call("TestStickDraws"),1)
            self.assertEqual(m.call("TestStyleX",1),20)
            self.assertEqual(m.call("TestStyleY",1),row_y)
            self.assertEqual(m.call("TestStickPosition",1),row_y+14)
            self.assertEqual(m.call("TestStickPosition",0),(-38) & 0xFFFFFFFF)
            self.assertEqual(m.call("TestStickDirection",0),(-1000)&0xFFFFFFFF)
            self.assertEqual(m.call("TestStickDirection",1),(-300)&0xFFFFFFFF)
            m.call("Settings_Set",11,0,1); m.call("TestStyleDraw")
            self.assertEqual(m.call("TestStickDraws"),1)
            m.call("Settings_Set",11,0,0)

    def test_lcancel_prefixed_result_keeps_window_outcome_and_measurement(self):
        m=self.m;m.init();m.write(14,1,1)
        m.call("TestStyleInit",1,4,1,1);m.call("TestStyleFormat",7,0,-30)
        text,colors,raw=styled_ascii(m,1)
        self.assertEqual(text,"7hl->4f/7f")
        self.assertEqual(colors[0][1],0xFFFFFFFF)
        self.assertEqual(colors[-1][1],0xFFA2BAFF)
        self.assertEqual(m.call("TestStyleTimingLine"),1)
        self.assertEqual(m.call("TestStylePrefix"),0xFFFFFFFF)
        self.assertEqual(m.call("TestStyleX",1),0)
        self.assertEqual(m.call("TestStyleScale100",1),100)
        m.native_text(raw)

    def test_message_identity_and_legacy_contract(self):
        for raw, owner in [(7, 20), (5, 16), (5, 28), (-1, 10), (13, 22), (13, 26), (64, 8)]:
            tag = self.m.call("OSD_MessageTag", raw, owner, 1, 1, 0)
            self.assertEqual(self.m.call("OSD_MessageKind", tag), raw & 0xFFFFFFFF)
            self.assertEqual(self.m.call("OSD_MessageSettings", tag), owner)
            self.assertEqual(self.m.call("OSD_MessageArgument", tag), 1)
        self.assertEqual(self.m.call("OSD_MessageSettings", -1), 0xFFFFFFFF)
        self.assertEqual(self.m.call("OSD_MessageSettings", 5), 0xFFFFFFFF)
        self.assertEqual(self.m.call("OSD_SameReplacement", 5, 16, 5, 28), 0)
        self.assertEqual(self.m.call("OSD_SameReplacement", 13, 22, 13, 26), 0)
        self.assertEqual(self.m.call("OSD_SameReplacement", 64, 8, 8, 8), 0)
        self.assertEqual(self.m.call("OSD_SameReplacement", 5, 16, 5, 16), 1)
        self.assertEqual(self.m.call("OSD_SameReplacement", -1, 10, -1, 10), 0)

    def test_timing_and_palette_colors(self):
        for frame, expected in [(0, 0xFFA2BAFF), (1, 0x00FFFFFF), (2, 0x8DFF6EFF), (3, 0xFFF000FF), (4, 0xFFA2BAFF), (99, 0xFFA2BAFF)]:
            self.assertEqual(self.m.call("OSD_TimingColor", frame), expected)
        expected = [0, 0xFFFFFFFF, 0xFF4646FF, 0x8DFF6EFF, 0x4691FFFF, 0xFFF000FF, 0x00FFFFFF, 0xFF50FFFF]
        for index, rgba in enumerate(expected):
            self.assertEqual(self.m.call("OSD_PaletteColor", index), rgba)
        self.assertEqual(self.m.call("OSD_PaletteColor", 99), 0xFFFFFFFF)

    def test_hop_colors_follow_hop_type_and_exact_first_frame(self):
        for frame in [0,1,2,3,20]:
            self.assertEqual(self.m.call("OSD_WavedashHopColor",1,frame),
                             0x00FFFFFF if frame == 1 else 0x8DFF6EFF)
            self.assertEqual(self.m.call("OSD_WavedashHopColor",0,frame),0xFFA2BAFF)

    def test_real_wavedash_assembly_colors_the_printed_hop_count_not_wavedash_timing(self):
        for wave,held,short,expected in [(1,2,1,0x8DFF6EFF),(2,1,1,0x00FFFFFF),
                                         (1,1,0,0xFFA2BAFF),(3,2,0,0xFFA2BAFF)]:
            m=Machine();m.init();m.call("TestCueInit");m.write(14,0,1)
            m.call("TestCueState",0,42,0,40,100)
            data=m.call("TestCueData",0);obj=m.call("TestCueObject",0)
            m.call("TestStyleInit",0,-1,0,1)
            m.cpu.mem_write(data+0x2408,struct.pack(">H",wave))
            m.cpu.mem_write(data+0x2428,struct.pack(">fI",0.0,short))
            m.cpu.mem_write(data+0x685,bytes([held]))
            m.cpu.mem_write(data+0x2438,b"\x04\0")  # One past input-log update since jump release.
            m.cpu.reg_write(gpr(13),0x804D6D5C)
            m.cpu.mem_write(0x80300000-0x6758,struct.pack(">Q",0x4330000080000000))
            m.cpu.mem_write(0x80300000-0x3D10,struct.pack(">f",0.017453292))
            m.cpu.mem_write(0x80005510,bytes.fromhex("386000004e800020"))  # Main fighter.
            m.cpu.mem_write(0x80099D80,bytes.fromhex("4e800020"))  # Return after the displaced instruction.
            address=m.symbols["Text_SetColor"]
            m.cpu.mem_write(0x803A74F0,struct.pack(">4I",0x3D800000|(address>>16),
                0x618C0000|(address&65535),0x7D8903A6,0x4E800420))
            for slot,name in [(21,"Message_Display"),(35,"OSD_WavedashHopColor")]:
                m.cpu.mem_write(0x80300000-200+slot*4,struct.pack(">I",m.symbols[name]))
            m.symbols["NativeWaveProducer"]=m.install_hook(0x80099D7C,0x80481000)
            m.call("NativeWaveProducer",obj)
            self.assertEqual(m.call("TestWaveFrame"),wave)
            self.assertEqual(m.call("TestWaveHop"),held)
            self.assertEqual(m.call("TestStyleColor",2),expected)

    def test_real_wavedash_assembly_ranks_the_angle_cyan_green_yellow_then_white(self):
        # 0 means the angle row was never recolored, so it keeps its white text.
        # Displayed angles are floored to 0.1: 20.05 shows 20.0, 20.15 shows 20.1.
        for degrees,expected in [(16.85,0x00FFFFFF),(20.05,0x00FFFFFF),(20.15,0x8DFF6EFF),(25.05,0x8DFF6EFF),
                                 (25.15,0xFFF000FF),(30.05,0xFFF000FF),(30.15,0),(60.0,0),(0.0,0)]:
            m=Machine();m.init();m.call("TestCueInit");m.write(14,0,1)
            m.call("TestCueState",0,42,0,40,100)
            data=m.call("TestCueData",0);obj=m.call("TestCueObject",0)
            m.call("TestStyleInit",0,-1,0,1)
            m.cpu.mem_write(data+0x2408,struct.pack(">H",1))
            m.cpu.mem_write(data+0x2428,struct.pack(">fI",degrees*0.017453292,1))
            m.cpu.mem_write(data+0x685,bytes([1]))
            m.cpu.mem_write(data+0x2438,b"\x04\0")
            m.cpu.reg_write(gpr(13),0x804D6D5C)
            m.cpu.mem_write(0x80300000-0x6758,struct.pack(">Q",0x4330000080000000))
            m.cpu.mem_write(0x80300000-0x3D10,struct.pack(">f",0.017453292))
            m.cpu.mem_write(0x80005510,bytes.fromhex("386000004e800020"))
            m.cpu.mem_write(0x80099D80,bytes.fromhex("4e800020"))
            address=m.symbols["Text_SetColor"]
            m.cpu.mem_write(0x803A74F0,struct.pack(">4I",0x3D800000|(address>>16),
                0x618C0000|(address&65535),0x7D8903A6,0x4E800420))
            for slot,name in [(21,"Message_Display"),(35,"OSD_WavedashHopColor")]:
                m.cpu.mem_write(0x80300000-200+slot*4,struct.pack(">I",m.symbols[name]))
            m.symbols["NativeWaveProducer"]=m.install_hook(0x80099D7C,0x80481000)
            m.call("NativeWaveProducer",obj)
            self.assertEqual(m.call("TestStyleColor",1),expected,degrees)
            self.assertEqual(m.call("TestStyleColor",2),0x00FFFFFF)  # Hop row is unchanged.

    def test_real_jc_shine_assembly_uses_actual_hop_duration_and_preserves_registers(self):
        for kind in (1,22):
            for jc,held,expected in [(1,2,0x8DFF6EFF),(2,1,0x00FFFFFF),(1,3,0xFFA2BAFF)]:
                m=Machine();m.init();m.call('TestCueInit');m.write(14,8,6)
                m.call('TestCueKind',0,kind);m.call('TestCueState',0,365,1,40,100)
                data=m.call('TestCueData',0);obj=m.call('TestCueObject',0)
                m.cpu.mem_write(data+0x23FC,struct.pack('>H',25)) # Ground JumpF.
                m.cpu.mem_write(data+0x2408,struct.pack('>H',jc))
                m.cpu.mem_write(data+0x685,bytes([held]))
                m.cpu.mem_write(data+0x2438,b'\x04\0') # Jump button held in newest input sample.
                m.cpu.mem_write(data+0x148,struct.pack('>f',3.0))
                m.cpu.reg_write(gpr(13),0x804D6D5C)
                m.cpu.mem_write(0x804D3EE0,struct.pack('>I',0x8045A6C0))
                m.cpu.mem_write(0x80300000-0x6758,struct.pack('>Q',0x4330000080000000))
                m.cpu.mem_write(0x8006B7F8,bytes.fromhex('4e800020'))
                address=m.symbols['Text_SetColor']
                m.cpu.mem_write(0x803A74F0,struct.pack('>4I',0x3D800000|(address>>16),0x618C0000|(address&65535),0x7D8903A6,0x4E800420))
                for slot,name in [(21,'Message_Display'),(35,'OSD_WavedashHopColor'),(36,'OSD_ShineBeforeIASA')]:
                    m.cpu.mem_write(0x80300000-200+slot*4,struct.pack('>I',m.symbols[name]))
                m.cpu.reg_write(gpr(30),obj);m.cpu.reg_write(gpr(31),data);m.cpu.reg_write(gpr(25),0x12345678)
                m.symbols['NativeJCProducer']=m.install_hook(0x8006B7F4,0x80481000)
                m.call('NativeJCProducer')
                self.assertEqual(m.call('TestWaveFrame'),jc);self.assertEqual(m.call('TestWaveHop'),held)
                self.assertEqual(m.call('TestStyleColor',2),expected)
                self.assertEqual(m.cpu.reg_read(gpr(25)),0x12345678)

    def test_boost_grab_ranks_its_window_backward_and_a_late_grab_red(self):
        # Testing found 3f gives the best boost grab and 1f the worst; from 4f the window has closed.
        for frame,expected in [(1,0xFFF000FF),(2,0x8DFF6EFF),(3,0x00FFFFFF),(4,0xFFA2BAFF),(9,0xFFA2BAFF)]:
            self.assertEqual(self.m.call("OSD_BoostGrabColor",frame),expected)
            m=Machine();m.init();m.write(14,14,1)
            m.call("TestStyleInit",14,frame,1,1);m.call("TestStyleDraw")
            self.assertEqual(m.call("TestStyleColor",1),expected,frame)
            self.assertEqual(m.call("TestStyleResultColor"),expected,frame)
        m=Machine();m.init();m.write(14,9,1)  # Other categories keep the best-frame rank.
        m.call("TestStyleInit",9,3,1,1);m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleColor",1),0xFFF000FF)

    def test_real_boost_grab_assembly_reports_window_grabs_and_presses_after_it(self):
        # 800D8B58 is Interrupt_Grab_FromDashAttack's boost grab. 800D8B6C is its path when it
        # doesn't, which reports a fresh LR press (shield, or Z, which sets it) once the
        # 0x2340 window timer has run out.
        LR,A=0x80000000,0x100
        for hook,pressed,timer,frame,enabled,reported in [
                (0x800D8B58,LR,1,3,1,True),
                (0x800D8B6C,LR,0,4,1,True),(0x800D8B6C,LR|A,0,7,1,True),
                (0x800D8B6C,A,0,5,1,False),   # A alone isn't a grab.
                (0x800D8B6C,0,0,5,1,False),   # No press this frame, as when shield's still held.
                (0x800D8B6C,LR,0,5,0,False)]: # Boost Grab's OSD is Off.
            m=Machine();m.init();m.call('TestCueInit');m.write(14,14,enabled)
            m.call('TestCueState',0,50,0,40,100)
            data=m.call('TestCueData',0);obj=m.call('TestCueObject',0)
            m.call('TestStyleInit',14,-1,1,1);m.call('TestWaitClear')
            m.cpu.mem_write(data+0x668,struct.pack('>I',pressed))
            m.cpu.mem_write(data+0x2340,struct.pack('>I',timer))
            m.cpu.mem_write(data+0x23F8,struct.pack('>H',frame))  # TM_FramesinCurrentAS
            m.cpu.reg_write(gpr(13),0x804D6D5C)
            m.cpu.mem_write(0x80005510,bytes.fromhex('386000004e800020'))  # Main fighter.
            m.cpu.mem_write(hook+4,bytes.fromhex('4e800020'))  # Return after the displaced instruction.
            m.cpu.mem_write(0x80300000-200+21*4,struct.pack('>I',m.symbols['Message_Display']))
            m.cpu.reg_write(gpr(30),obj);m.cpu.reg_write(gpr(31),data)
            m.symbols['NativeBoostGrab']=m.install_hook(hook,0x80481000)
            # The displaced instruction: addi r3,r30,0 or lwz r3,0x2340(r31).
            self.assertEqual(m.call('NativeBoostGrab'),obj if hook == 0x800D8B58 else timer)
            self.assertEqual(m.cpu.reg_read(gpr(31)),data)
            if not reported:
                self.assertEqual(m.call('TestWaitTag'),0,(hook,pressed,enabled))
                continue
            tag=m.call('TestWaitTag')
            self.assertEqual(m.call('OSD_MessageKind',tag),14)
            self.assertEqual(m.call('OSD_MessageSettings',tag),14)
            self.assertEqual(m.call('OSD_MessageArgument',tag),1)
            self.assertEqual(m.call('OSD_MessageFailed',tag),int(hook == 0x800D8B6C))  # Reads FAIL Nf.
            self.assertEqual(m.call('TestWaitFrame'),frame)
            m.call('TestStyleDraw')
            self.assertEqual(m.call('TestStyleColor',1),m.call('OSD_BoostGrabColor',frame))

    def test_a_failed_tag_reads_fail_and_its_frame_but_shine_fail_stays_bare(self):
        tag=self.m.call("OSD_MessageTag",14,14,1,1,0)
        self.assertEqual(self.m.call("OSD_MessageFailed",tag),0)
        self.assertEqual(self.m.call("OSD_MessageFailed",tag|(1<<29)),1)
        self.assertEqual(self.m.call("OSD_MessageFailed",(1<<29)|5),0)  # Untagged kinds have no flag.
        self.assertEqual(self.m.call("OSD_MessageBestFrame",tag|(1<<29)),1)
        for failed,frame,hitlag,expected in [(2,5,0,"FAIL 5f"),(2,12,3,"3hl->FAIL 12f"),(1,15,0,"FAIL")]:
            m=Machine();m.init();m.write(14,14,1)
            m.call("TestStyleInit",14,frame,1,1);m.call("TestStyleFailed",failed)
            m.call("TestStyleFormat",hitlag,0,-15)
            text,colors,raw=styled_ascii(m,1)
            self.assertEqual(text,expected)
            self.assertEqual(colors[-1][1],0xFFA2BAFF)
            self.assertIn(b"\x1bFFA2BAFF"+expected.split("->")[-1].encode(),raw)
            m.native_width(m.native_text(raw))

    def test_cpu_override_hides_owned_messages_live_and_preserves_humans_and_general_feedback(self):
        m=self.m; m.init(); m.call("TestCueInit")
        m.write(14,20,6)
        m.call("TestCuePlayer",2,1,1)  # CPU is identified by player type, not port number.
        m.call("TestStyleInit",20,3,1,1); m.call("TestStyleQueue",2)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"),0)
        self.assertEqual(m.call("TestStyleColor",1),0xFFF000FF)
        m.write(11,8,1)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"),1)
        self.assertEqual(m.call("TestStyleBackgrounds"),1)
        self.assertEqual(m.read(14,20),6)
        m.call("TestStyleQueue",0); m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"),0)
        m.call("TestStyleInit",-1,-1,1,1); m.call("TestStyleQueue",2)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"),1)  # Untagged CPU-owned messages are covered too.
        m.call("TestStyleQueue",6); m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"),0)
        m.call("TestStyleQueue",2); m.write(11,8,0); m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"),0)
        m.call("TestStyleInit",20,3,1,1); m.write(11,0,1); m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"),1)  # ALL override still independently covers humans.

    def test_hitlag_and_turn_colors_share_one_positioned_row(self):
        m=self.m;m.init();m.write(14,8,1)
        for first,result,second in [(1,1,0),(2,3,0),(3,1,1)]:
            m.call("TestStyleInit",8,result,1,1);m.call("TestStyleTurn",first,second)
            m.call("TestStyleFormat",3,0,-15)
            text,colors,raw=styled_ascii(m,1)
            self.assertEqual(text,f"3hl->{first}trn->{result}"+("trn" if second else "f"))
            self.assertEqual(colors[0][1],0xFFFFFFFF)
            self.assertEqual(colors[5][1],m.call("OSD_TimingColor",first))
            self.assertEqual(colors[-1][1],0xFFA2BAFF if second else m.call("OSD_TimingColor",result))
            self.assertEqual(m.call("TestStyleX",1),0)
            self.assertEqual(m.call("TestStyleY",1),15)
            self.assertEqual(m.call("TestStylePrefix"),0xFFFFFFFF)
            encoded=m.native_text(raw)
            self.assertIn(b"\x0c\xff\xff\xff",encoded)
            self.assertIn(b"\x0c"+colors[-1][1].to_bytes(4,"big")[:3],encoded)

    def test_source_first_timing_tag_reads_string_and_integer_with_their_actual_types(self):
        m=self.m
        source=0x80402000; m.cpu.mem_write(source,b"Landing\0")
        tag=m.call("OSD_MessageTag",5,16,2,2,0)|(1<<22)
        self.assertEqual(m.call("TestTimingArgument",tag,0,0,0,source,3),3)
        self.assertEqual(m.call("OSD_MessageLine",tag),2)

    def test_non_one_best_frame_does_not_change_measurement(self):
        tag = self.m.call("OSD_MessageTag", 8, 8, 1, 1, 0) | (4 << 23)
        self.assertEqual(self.m.call("OSD_MessageBestFrame", tag), 5)
        self.assertEqual(self.m.call("TestTimingArgument", tag, 0, 0, 0, 5), 5)
        for frame, color in [(4, 0xFFA2BAFF), (5, 0x00FFFFFF), (6, 0x8DFF6EFF), (7, 0xFFF000FF), (8, 0xFFA2BAFF)]:
            self.assertEqual(self.m.call("OSD_TimingColorFor", frame, 5), color)

    def test_draw_applies_late_title_and_best_frame_colors(self):
        m = self.m
        m.init()
        m.write(14, 8, 7)
        m.call("TestStyleInit", 8, 5, 1, 5)
        m.call("TestStyleCallerColor", 0, 0x8DFF6EFF)
        m.call("TestStyleCallerColor", 1, 0xFFA2BAFF)
        m.call("TestStyleCallerColor", 2, 0x123456FF)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleColor", 0), 0xFF50FFFF)
        self.assertEqual(m.call("TestStyleColor", 1), 0x00FFFFFF)
        self.assertEqual(m.call("TestStyleColor", 2), 0x123456FF)
        self.assertEqual(m.call("TestStyleHidden"), 0)

    def test_off_and_event_owned_messages_keep_safe_objects(self):
        m = self.m
        m.init()
        m.call("TestStyleInit", 20, 2, 1, 1)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"), 1)
        self.assertEqual(m.call("TestStyleBackgrounds"), 0)
        m.write(14, 20, 4)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"), 0)
        self.assertEqual(m.call("TestStyleBackgrounds"), 1)
        m.call("TestStyleInit", -1, -1, 1, 1)
        m.call("TestStyleCallerColor", 0, 0x112233FF)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"), 0)
        self.assertEqual(m.call("TestStyleColor", 0), 0x112233FF)

    def test_native_tag_and_vararg_snapshot(self):
        native_tag = self.m.call("TestOSDTag", 7)
        c_tag = self.m.call("OSD_MessageTag", 7, 20, 1, 1, 0)
        self.assertEqual(native_tag, c_tag)
        self.assertEqual(self.m.call("TestTimingArgument", native_tag, 0, 0, 0, 3), 3)
        lc = self.m.call("OSD_MessageTag", 1, 1, 2, 1, 0)
        self.assertEqual(self.m.call("TestTimingArgument", lc, 0, 0, 0, 75, 2), 2)
        no_time = self.m.call("OSD_MessageTag", 9, 9, 0, 1, 0)
        self.assertEqual(self.m.call("TestTimingArgument", no_time, 0, 0, 0, 123), 0xFFFFFFFF)
        wave = self.m.call("OSD_MessageTag", 0, 0, 1, 0, 1)
        self.assertEqual(self.m.call("OSD_MessageInline", wave), 1)
        self.assertEqual(self.m.call("OSD_MessageLine", wave), 0)

    def test_master_off_hides_existing_messages_and_restores_choices(self):
        m = self.m
        m.init()
        m.write(14, 20, 6)
        m.write(11, 1, 1)
        before = m.record()
        m.call("TestStyleInit", 20, 2, 1, 1)
        m.call("TestStyleDraw")
        m.write(16, 6, 1)
        self.assertEqual(m.read(16, 6), 1)
        self.assertEqual(m.read(15, 6), 0)  # Master is not an OSD mask bit.
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"), 1)
        self.assertEqual(m.call("TestStyleBackgrounds"), 1)
        self.assertEqual(m.read(11, 1), 1)  # Trails remain On.
        m.call("TestStyleInit", -1, -1, 1, 1)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"), 0)
        m.write(16, 6, 0)
        self.assertEqual(m.record(), before)
        m.call("TestStyleInit", 20, 2, 1, 1)
        m.call("TestStyleDraw")
        self.assertEqual(m.call("TestStyleHidden"), 0)
        self.assertEqual(m.call("TestStyleColor", 0), 0x00FFFFFF)


class OSDEditorTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine()
        self.m.init()

    def label(self, m, row, length):
        return ''.join(chr(m.call("TestEditorLabelChar", row, i)) for i in range(length))

    def test_cpu_override_editor_row_and_saved_bit_are_independent(self):
        m=self.m
        cpu = editor_row(29)[1]
        m.write(14,20,6); m.write(15,29,1)  # An unknown old enable bit must survive this row allocation.
        reserved=bytearray(m.record()); reserved[40:44]=b"\xf0ABC"; m.put(reserved)
        m.call("TestEditorInit"); m.call("TestEditorInput",MENU_A,cpu)
        self.assertEqual(m.read(11,8),1)
        self.assertEqual(m.record()[40:44],b"\xf4ABC")
        self.assertEqual(m.read(15,29),1)
        self.assertEqual(m.read(14,20),6)
        self.assertEqual(m.call("TestEditorHidden",cpu),0)
        m.call("TestEditorAnimate",cpu); m.call("TestSettingsEditorWrite",PHYSICAL[cpu],m.call("TestEditorCache",cpu))
        saved=m.record(); fresh=Machine(); fresh.put(saved); fresh.call("TestEditorInit")
        self.assertEqual(fresh.call("Settings_Get",11,8),1)
        for id,label in [(30,"A-Smash Release"),(29,"OVERRIDE CPU OSDS OFF"),(6,"OVERRIDE ALL OSDS OFF")]:
            self.assertEqual(self.label(fresh,editor_row(id)[1],len(label)),label)
        self.assertEqual(fresh.record(),saved)

    def test_overrides_sit_in_the_bottom_right_below_a_blank_row(self):
        self.assertEqual(EDITOR[0][26:], [255, 29, 6])
        m = self.m; m.call("TestEditorInit")
        self.assertEqual(m.call("TestEditorHidden", 26), 1)
        self.assertEqual(self.label(m, 27, 8), "OVERRIDE")
        self.assertEqual(self.label(m, 28, 8), "OVERRIDE")

    def test_every_setting_has_exactly_one_row_and_all_osds_are_on_page_one(self):
        rows = [id for page in EDITOR[:2] for id in page if id != 255]
        self.assertEqual(sorted(rows), sorted(IDS + [30, 27, 29, 6, 2, 4, 7, 17, 11, 23, 25, 31, 34, 35, 36, 37, 38, 39, 40, 41, 42,
                                                     43, 44, 45, 46, 47, 48, 49, 50, 51]))
        self.assertTrue(set(IDS + [30, 27]) <= set(EDITOR[0]))
        # The positions page keeps every OSD row where page one has it.
        self.assertEqual(EDITOR[2][:27], EDITOR[0][:27])
        for page in range(3):
            for native, row in zip(PHYSICAL, range(29)):
                self.assertEqual(self.m.call("TMSettings_EditorIDFor", page, native), EDITOR[page][row])
        self.assertEqual(self.m.call("TMSettings_EditorIDFor", 3, 0), 255)

    def test_overlay_page_keeps_each_section_in_one_column(self):
        character = [2, 4, 39, 40, 7, 17, 11, 25, 36, 41, 42, 50, 51]
        gameplay, stage, timers, debug, legend = [23, 49], [35, 31, 38], [34], [37], [43, 44, 45, 46, 47, 48]
        self.assertEqual(EDITOR[1][:15], character + gameplay)  # The column has no row left for a gap.
        # The column break separates sections, so the right column starts with one. The line
        # colors' legend takes the bottom-right corner.
        self.assertEqual(EDITOR[1][15:], stage + [255] + timers + [255] + debug + [255] + legend)
        m = self.m; open_editor(m, 1)
        m.call("TestEditorInput", 0, 0)  # Next idle frame re-hides the gaps.
        for row in (18, 20): self.assertEqual(m.call("TestEditorHidden", row), 1)
        for row in (13, 14): self.assertEqual(m.call("TestEditorHidden", row), 0)
        for row, label in ((2, "Hitbox Trails See-Thru"), (3, "Hitbox Trails Behind"), (8, "Invincibility Stoplight"),
                           (10, "Threat Lines (You)"), (11, "Hop Peak Lines (You)"), (12, "Up-B Overlay (You)"),
                           (13, "Infinite Shields"), (14, "Full Charge B Moves"),
                           (15, "Blast Zone Overlay"), (16, "Randall Overlay"),
                           (17, "Randall Timer Minimap"), (19, "Don't Reset Timers")):
            self.assertEqual(self.label(m, row, len(label)), label)

    def test_randall_timer_row_sits_under_randall_overlay_and_saves_its_own_word_80_bit(self):
        TIMER = 14  # TM_FLAG_RANDALL_TIMER.
        extension = 0x8045A6C0 + 0x1AE0
        m = self.m
        self.assertEqual(m.call("Settings_Get", 11, TIMER), 0)  # Off by default.
        self.assertEqual(editor_row(38), (1, editor_row(31)[1] + 1))
        open_editor(m, 1)
        row = editor_row(38)[1]
        self.assertEqual(self.label(m, row, len("Randall Timer Minimap") + 1), "Randall Timer Minimap\0")
        self.assertEqual(self.choice(m, row), "Off")
        m.call("Settings_Set", 11, 12, 0)  # Create the extension record.
        core = m.record()
        byte82 = m.cpu.mem_read(extension + 82, 1)[0]
        m.call("TestEditorInput", MENU_A, row)
        self.assertEqual((m.call("Settings_Get", 11, TIMER), self.choice(m, row)), (1, "On"))
        self.assertEqual(m.cpu.mem_read(extension + 82, 1)[0], byte82 | 0x10)  # Word 80 bit 20.
        self.assertEqual(m.record(), core)  # Nothing in the core record.
        m.call("TestEditorAnimate", row)
        # The native exit save writes the row back unchanged.
        m.call("TestSettingsEditorWrite", PHYSICAL[row], m.call("TestEditorCache", row))
        self.assertEqual(m.call("Settings_Get", 11, TIMER), 1)
        for flag in (9, 10, 11, 12, 13):  # Randall Overlay and the other extension flags stay Off.
            self.assertEqual(m.call("Settings_Get", 11, flag), 0)
        m.call("TestEditorInput", MENU_B, row)
        self.assertEqual((m.call("Settings_Get", 11, TIMER), self.choice(m, row)), (0, "Off"))
        self.assertEqual(m.cpu.mem_read(extension + 82, 1)[0], byte82)

    def test_debug_menu_row_sits_under_dont_reset_timers_and_saves_its_own_word_80_bit(self):
        DEBUG_OFF = 13  # TM_FLAG_DEBUG_CONSOLE_OFF.
        extension = 0x8045A6C0 + 0x1AE0
        m = self.m
        self.assertEqual(m.call("Settings_Get", 11, DEBUG_OFF), 0)  # Off by default.
        row = 21  # Under Don't Reset Timers and a gap.
        self.assertEqual(editor_row(37), (1, row))
        open_editor(m, 1)
        m.call("TestEditorInput", 0, 0)  # Next idle frame re-hides the gaps.
        self.assertEqual(m.call("TestEditorHidden", row - 1), 1)  # The gaps around it.
        self.assertEqual(m.call("TestEditorHidden", row + 1), 1)
        self.assertEqual(m.call("TestEditorHidden", row), 0)
        label = "Disable Dev Debug Menu"
        self.assertEqual(self.label(m, row, len(label) + 1), label + "\0")
        self.assertEqual(self.choice(m, row), "Off")
        # 0.9 times the other rows' size both ways, so it fits the column.
        self.assertEqual([m.call("TestEditorScale100", row, axis) for axis in (0, 1)], [70, 90])
        self.assertEqual([m.call("TestEditorScale100", 19, axis) for axis in (0, 1)], [78, 100])
        m.call("Settings_Set", 11, 12, 0)  # Create the extension record.
        core = m.record()
        byte81 = m.cpu.mem_read(extension + 81, 1)[0]
        m.call("TestEditorInput", MENU_A, row)
        self.assertEqual((m.call("Settings_Get", 11, DEBUG_OFF), self.choice(m, row)), (1, "On"))
        self.assertEqual(m.cpu.mem_read(extension + 81, 1)[0], byte81 | 0x02)  # Word 80 bit 9.
        self.assertEqual(m.record(), core)  # Nothing in the core record.
        m.call("TestEditorAnimate", row)
        # The native exit save writes the row back unchanged.
        m.call("TestSettingsEditorWrite", PHYSICAL[row], m.call("TestEditorCache", row))
        self.assertEqual(m.call("Settings_Get", 11, DEBUG_OFF), 1)
        for flag in (7, 9, 10, 11, 12):  # Its neighbors stay Off.
            self.assertEqual(m.call("Settings_Get", 11, flag), 0)
        m.call("TestEditorInput", MENU_B, row)
        self.assertEqual((m.call("Settings_Get", 11, DEBUG_OFF), self.choice(m, row)), (0, "Off"))
        self.assertEqual(m.cpu.mem_read(extension + 81, 1)[0], byte81)

    def test_threat_lines_and_you_overlay_rows_sit_under_invincibility_stoplight_and_save_their_global_flags_bits(self):
        extension = 0x8045A6C0 + 0x1AE0
        flags = extension - 32 - 4  # Score slot 19, below the event name colors.
        # TM_FLAG_THREAT_LINES and _YOU: byte 0 bits 0 and 1, then TM_FLAG_HOP_LINES_YOU and
        # TM_FLAG_UPB_OVERLAY_YOU: bits 6 and 7, the rows under Invincibility Stoplight.
        rows = ((41, 18, 0x01, "Threat Lines (Opps)"), (42, 19, 0x02, "Threat Lines (You)"),
                (50, 24, 0x40, "Hop Peak Lines (You)"), (51, 25, 0x80, "Up-B Overlay (You)"))
        self.assertEqual([editor_row(id) for id, *_ in rows], [(1, editor_row(36)[1] + 1 + i) for i in range(4)])
        for id, flag, bit, label in rows:
            with self.subTest(label=label):
                m = Machine(); m.init()
                others = [each for _, each, *_ in rows if each != flag]
                self.assertEqual(m.call("Settings_Get", 11, flag), 0)  # Off by default.
                open_editor(m, 1)
                row = editor_row(id)[1]
                self.assertEqual(self.label(m, row, len(label) + 1), label + "\0")
                self.assertEqual(self.choice(m, row), "Off")
                self.assertEqual([m.call("TestEditorScale100", row, axis) for axis in (0, 1)], [78, 100])
                m.call("Settings_Set", 11, 12, 0)  # Create the extension record.
                core = m.record()
                record = bytes(m.cpu.mem_read(extension, 92))
                self.assertEqual(m.cpu.mem_read(flags, 1)[0], 0)
                m.call("TestEditorInput", MENU_A, row)
                self.assertEqual((m.call("Settings_Get", 11, flag), self.choice(m, row)), (1, "On"))
                self.assertEqual(m.cpu.mem_read(flags, 1)[0], bit)
                for other in others:  # The other rows' bits stay Off.
                    self.assertEqual(m.call("Settings_Get", 11, other), 0)
                self.assertEqual(bytes(m.cpu.mem_read(extension, 92)), record)  # Nothing in the record,
                self.assertEqual(m.record(), core)  # or the core record.
                m.call("TestEditorAnimate", row)
                # The native exit save writes the row back unchanged.
                m.call("TestSettingsEditorWrite", PHYSICAL[row], m.call("TestEditorCache", row))
                self.assertEqual(m.call("Settings_Get", 11, flag), 1)
                for each in (9, 10, 11, 12, 13, 14, TRANSLUCENT, *RETIRED_TRAILS, 22, 23, *others):  # The other extension flags stay Off.
                    self.assertEqual(m.call("Settings_Get", 11, each), 0)
                m.call("TestEditorInput", MENU_B, row)
                self.assertEqual((m.call("Settings_Get", 11, flag), self.choice(m, row)), (0, "Off"))
                self.assertEqual(m.cpu.mem_read(flags, 1)[0], 0)

    def test_translucent_row_sits_under_the_trail_rows(self):
        self.assertEqual([editor_row(id) for id in TRAIL_ROWS], [(1, 0), (1, 1), (1, 2)])
        m = self.m
        open_editor(m, 1)
        label = "Hitbox Trails See-Thru"
        self.assertEqual(self.label(m, 2, len(label) + 1), label + "\0")
        self.assertEqual(self.choice(m, 2), "Off")
        self.assertEqual([m.call("TestEditorScale100", 2, axis) for axis in (0, 1)], [78, 100])

    def test_behind_row_sits_under_see_thru_and_saves_the_global_flags_bit(self):
        BEHIND = 22  # TM_FLAG_TRAILS_BEHIND: byte 0 bit 4 of the global flags word.
        extension = 0x8045A6C0 + 0x1AE0
        flags = extension - 32 - 4  # Score slot 19, below the event name colors.
        m = self.m
        self.assertEqual(editor_row(40), (1, editor_row(39)[1] + 1))
        self.assertEqual(m.call("Settings_Get", 11, BEHIND), 0)  # Off by default.
        open_editor(m, 1)
        row = editor_row(40)[1]
        label = "Hitbox Trails Behind"
        self.assertEqual(self.label(m, row, len(label) + 1), label + "\0")
        self.assertEqual(self.choice(m, row), "Off")
        self.assertEqual([m.call("TestEditorScale100", row, axis) for axis in (0, 1)], [78, 100])
        m.call("Settings_Set", 11, 12, 0)  # Create the extension record.
        core = m.record()
        record = bytes(m.cpu.mem_read(extension, 92))
        self.assertEqual(m.cpu.mem_read(flags, 1)[0], 0)
        m.call("TestEditorInput", MENU_A, row)
        self.assertEqual((m.call("Settings_Get", 11, BEHIND), self.choice(m, row)), (1, "On"))
        self.assertEqual(m.cpu.mem_read(flags, 1)[0], 0x10)
        self.assertEqual(bytes(m.cpu.mem_read(extension, 92)), record)  # Nothing in the record,
        self.assertEqual(m.record(), core)  # or the core record.
        m.call("TestEditorAnimate", row)
        # The native exit save writes the row back unchanged.
        m.call("TestSettingsEditorWrite", PHYSICAL[row], m.call("TestEditorCache", row))
        self.assertEqual(m.call("Settings_Get", 11, BEHIND), 1)
        for each in (VF, INSTANT, TRANSLUCENT, 18, 19, 20, 21):  # The trails, See-Thru and the other global flags stay Off.
            self.assertEqual(m.call("Settings_Get", 11, each), 0)
        m.call("TestEditorInput", MENU_B, row)
        self.assertEqual((m.call("Settings_Get", 11, BEHIND), self.choice(m, row)), (0, "Off"))
        self.assertEqual(m.cpu.mem_read(flags, 1)[0], 0)

    def test_full_charge_row_sits_under_infinite_shields_and_saves_the_global_flags_bit(self):
        FULL_CHARGE = 23  # TM_FLAG_FULL_CHARGE: byte 0 bit 5 of the global flags word.
        extension = 0x8045A6C0 + 0x1AE0
        flags = extension - 32 - 4  # Score slot 19, below the event name colors.
        m = self.m
        self.assertEqual(editor_row(49), (1, editor_row(23)[1] + 1))
        self.assertEqual(m.call("Settings_Get", 11, FULL_CHARGE), 0)  # Off by default.
        open_editor(m, 1)
        row = editor_row(49)[1]
        label = "Full Charge B Moves"
        self.assertEqual(self.label(m, row, len(label) + 1), label + "\0")
        self.assertEqual(self.choice(m, row), "Off")
        m.call("Settings_Set", 11, 12, 0)  # Create the extension record.
        core = m.record()
        record = bytes(m.cpu.mem_read(extension, 92))
        self.assertEqual(m.cpu.mem_read(flags, 1)[0], 0)
        m.call("TestEditorInput", MENU_A, row)
        self.assertEqual((m.call("Settings_Get", 11, FULL_CHARGE), self.choice(m, row)), (1, "On"))
        self.assertEqual(m.cpu.mem_read(flags, 1)[0], 0x20)
        self.assertEqual(bytes(m.cpu.mem_read(extension, 92)), record)  # Nothing in the record,
        self.assertEqual(m.record(), core)  # or the core record.
        m.call("TestEditorAnimate", row)
        # The native exit save writes the row back unchanged.
        m.call("TestSettingsEditorWrite", PHYSICAL[row], m.call("TestEditorCache", row))
        self.assertEqual(m.call("Settings_Get", 11, FULL_CHARGE), 1)
        for each in (5, 18, 19, 20, 21, 22):  # Infinite Shields and the other global flags stay Off.
            self.assertEqual(m.call("Settings_Get", 11, each), 0)
        m.call("TestEditorInput", MENU_B, row)
        self.assertEqual((m.call("Settings_Get", 11, FULL_CHARGE), self.choice(m, row)), (0, "Off"))
        self.assertEqual(m.cpu.mem_read(flags, 1)[0], 0)

    def test_each_trail_row_changes_only_itself_and_saving_keeps_them(self):
        m = self.m
        m.cpu.mem_write(0x804DB6A0 - 0x6AE8, struct.pack(">ff", 3.0, 9.0))  # Checkbox Off, On.
        rows = [editor_row(id)[1] for id in TRAIL_ROWS]
        def shown(): return [self.choice(m, row) for row in rows]
        def cached(): return [m.call("TestEditorCache", row) for row in rows]
        def saved(): return [m.call("Settings_Get", 11, flag) for flag in TRAIL_FLAGS]
        m.call("Settings_Set", 11, VF, 1); m.call("Settings_Set", 11, INSTANT, 1)
        open_editor(m, 1)
        self.assertEqual(cached(), [1, 1, 0])
        m.call("TestEditorInput", MENU_A, rows[2])  # Hitbox Trails See-Thru.
        self.assertEqual(shown(), ["On", "On", "On"])
        # The trail rows keep their Booleans and checkboxes.
        self.assertEqual(cached()[:2], [1, 1])
        self.assertEqual([m.call("TestEditorBoxFrame", row) for row in rows[:2]], [9, 9])
        m.call("TestEditorAnimate", rows[2])
        for row, native in enumerate(PHYSICAL):  # The native exit pass writes every row back.
            m.call("TestSettingsEditorWrite", native, m.call("TestEditorCache", row))
        self.assertEqual(saved(), [1, 1, 1])
        m.call("TestEditorInput", MENU_A, rows[0])  # Hitbox Trails Very Fast.
        self.assertEqual(shown(), ["Off", "On", "On"])
        m.call("TestEditorInput", MENU_R, rows[0])  # A page switch saves the same way.
        self.assertEqual(saved(), [0, 1, 1])

    def test_checkboxes_are_posed_from_the_page_shown_not_the_previous_page(self):
        m = self.m
        frames = 0x804DB6A0 - 0x6AE8
        m.cpu.mem_write(frames, struct.pack(">ff", 3.0, 9.0))  # Off, On
        m.call("Settings_Set", 14, 9, 7)  # Powershield Frame On at page 1 row 15, where Blast Zone Overlay sits on page 2.
        m.call("TestEditorInit")
        row = editor_row(9)[1]
        self.assertEqual(m.call("TestEditorBoxFrame", row), 9)
        self.assertEqual(m.call("TestEditorBoxFrame", 7), 3)  # Gap rows are posed Off.
        m.call("TestEditorInput", MENU_L, 0); m.call("TestEditorInput", MENU_R, 0)
        m.call("TestEditorReload")
        self.assertEqual(editor_row(35), (1, row))
        self.assertEqual(m.call("Settings_Get", 11, 11), 0)  # No saved Blast Zone Overlay setting.
        self.assertEqual(m.call("TestEditorBoxFrame", row), 3)
        for r in range(29):
            self.assertEqual(m.call("TestEditorBoxFrame", r), 9 if m.call("TestEditorCache", r) else 3)

    def test_renamed_rows_match_in_game_titles(self):
        m = self.m; m.call("TestEditorInit")
        self.assertEqual(self.label(m, editor_row(16)[1], 10), "Act OoWait")
        self.assertEqual(self.label(m, editor_row(18)[1], 10), "Act OoJump")
        self.assertEqual(self.label(m, editor_row(27)[1], 12), "Act OoAttack")
        self.assertEqual(EDITOR[0][8:13], [3, 16, 27, 18, 28])  # Grouped with the other Act Oo* rows.

    def test_native_palette_cycle_and_exit_snapshot(self):
        m = self.m
        row = editor_row(20)[1]  # Fastfall Timing.
        m.write(14, 20, 6)
        m.write(15, 15, 1)  # Reserved event bit must survive.
        m.call("TestEditorInit")
        self.assertEqual(m.call("TestEditorChoiceChar", row, 0), ord("C"))
        self.assertEqual(m.call("TestEditorColor", row), 0x00FFFFFF)
        self.assertEqual(m.call("TestEditorInput", MENU_A, row), 1)
        self.assertEqual(m.read(14, 20), 7)
        self.assertEqual(m.call("TestEditorChoiceChar", row, 0), ord("M"))
        # Orange..Lavender follow Magenta; the core keeps their nearest original color.
        for color, initial, fallback in zip(range(8, 16), "OPPTLGSL", (5, 7, 7, 6, 3, 1, 4, 7)):
            self.assertEqual(m.call("TestEditorInput", MENU_A, row), 1)
            self.assertEqual(m.call("Settings_Get", 14, 20), color)
            self.assertEqual(m.read(14, 20), fallback)
            self.assertEqual(m.call("TestEditorChoiceChar", row, 0), ord(initial))
            self.assertEqual(m.call("TestEditorColor", row), m.call("OSD_PaletteColor", color))
        self.assertEqual(m.call("TestEditorInput", MENU_A, row), 1)
        self.assertEqual(m.read(14, 20), 0)
        self.assertEqual(m.call("Settings_Get", 14, 20), 0)
        self.assertEqual(m.call("TestEditorCache", row), 1)  # Native detects the changed Boolean.
        self.assertEqual(bytes(m.cpu.mem_read(0x804A04F4, 1)), b"\0")
        m.call("TestEditorAnimate", row)
        self.assertEqual(m.call("TestEditorCache", row), 0)
        self.assertEqual(m.call("TestEditorInput", MENU_B, row), 1)  # B steps backward.
        self.assertEqual(m.call("Settings_Get", 14, 20), 15)
        self.assertEqual(m.read(14, 20), 7)
        self.assertEqual(m.call("TestEditorCache", row), 0)
        self.assertEqual(bytes(m.cpu.mem_read(0x804A04F4, 1)), b"\1")
        m.call("TestEditorAnimate", row)
        self.assertEqual(m.call("TestEditorCache", row), 1)
        # The native exit pass saves Boolean rows: chosen Lavender remains Lavender.
        m.write(16, 20, m.call("TestEditorCache", row))
        self.assertEqual(m.call("Settings_Get", 14, 20), 15)
        self.assertEqual(m.read(15, 15), 1)

    def test_master_and_trails_are_independent_boolean_rows(self):
        m = self.m
        for id in IDS:
            m.write(14, id, (id % 7) + 1)
        before = m.record()
        m.call("TestEditorInit")
        master = editor_row(6)[1]
        m.call("TestEditorInput", MENU_A, master)
        self.assertEqual(m.read(11, 0), 1)
        m.call("TestEditorInput", MENU_R, master)
        m.call("TestEditorReload")
        for id, flag in [(2, 1), (4, 2)]:
            row = editor_row(id)[1]
            m.call("TestEditorInput", MENU_A, row)
            self.assertEqual(m.read(11, flag), 1)
            self.assertEqual(m.call("TestEditorChoiceChar", row, 1), ord("n"))
            m.call("TestEditorAnimate", row)
        self.assertEqual(m.record()[:10], before[:10])
        self.assertEqual(m.record()[11:], before[11:])
        self.assertEqual([m.read(11, flag) for flag in range(3)], [1, 1, 1])
        m.call("TestEditorInput", MENU_L, 0); m.call("TestEditorReload")
        m.call("TestEditorInput", MENU_B, master)
        self.assertEqual([m.read(11, flag) for flag in range(3)], [0, 1, 1])

    def test_unused_rows_and_navigation_do_not_edit_settings(self):
        m = self.m
        m.call("TestEditorInit")
        before = m.record()
        for row in [7, 26, 29, 65535]:
            self.assertEqual(m.call("TestEditorInput", MENU_A, row), 1)
            self.assertEqual(m.call("TestEditorInput", MENU_B, row), 1)
        for button in [1, 2, 4, 8, 0x10, 0x100, 0x400, 0x800, 0x1000]:
            self.assertEqual(m.call("TestEditorInput", button, 0), 0)
        self.assertEqual(m.record(), before)

    def test_native_editor_future_format_uses_private_defaults(self):
        m = self.m
        future = bytearray(m.record())
        future[10] = 0
        m.put(future)
        m.call("TestEditorInit")
        m.call("TestEditorInput", MENU_A, editor_row(20)[1])
        self.assertEqual(m.call("Settings_Get", 14, 20), 1)
        m.call("TestEditorInput", MENU_A, editor_row(6)[1])
        self.assertEqual(m.call("Settings_Get", 11, 0), 1)
        self.assertEqual(m.record(), bytes(future))

    def test_native_palette_and_master_round_trip_into_fresh_service(self):
        m = self.m
        fastfall, master = editor_row(20)[1], editor_row(6)[1]
        m.call("TestEditorInit")
        for _ in range(6):
            m.call("TestEditorInput", MENU_A, fastfall)
        m.call("TestEditorAnimate", fastfall)
        m.call("TestEditorInput", MENU_A, master)
        m.call("TestEditorAnimate", master)
        m.write(16, 20, m.call("TestEditorCache", fastfall))
        m.write(16, 6, m.call("TestEditorCache", master))
        fresh = Machine()
        fresh.put(m.record())
        fresh.call("TestEditorInit")
        self.assertEqual(fresh.call("Settings_Get", 14, 20), 6)
        self.assertEqual(fresh.call("Settings_Get", 11, 0), 1)
        self.assertEqual(fresh.call("TestEditorChoiceChar", fastfall, 0), ord("C"))
        fresh.call("TestEditorInput", MENU_A, master)
        self.assertEqual(fresh.call("Settings_Get", 14, 20), 6)
        self.assertEqual(fresh.call("Settings_Get", 11, 0), 0)

    def test_grouped_editor_gaps_and_native_exit_keep_every_preference(self):
        m = self.m
        for i, id in enumerate(IDS):
            m.write(14, id, (i % 7) + 1)
        for flag in range(8):
            m.write(11, flag, flag & 1)
        m.write(15, 15, 1)  # Reserved event preference survives menu exit.
        for page in range(2):
            open_editor(m, page)
            for row, native in enumerate(PHYSICAL):
                id = EDITOR[page][row]
                if page == 0: self.assertEqual(m.call("TMSettings_EditorID", native), id)
                self.assertEqual(m.call("TestEditorHidden", row), int(id == 255))
                self.assertEqual(m.call("TestSettingsEditorRow", native), m.call("TestEditorCache", row))
            # Lockout Timers palette on page 1, Run Turnaround flag on page 2.
            row = editor_row(12)[1] if page == 0 else editor_row(17)[1]
            m.call("TestEditorInput", MENU_A, row)
            m.call("TestEditorAnimate", row)
            before = m.record()
            for row, native in enumerate(PHYSICAL):
                m.call("TestSettingsEditorWrite", native, m.call("TestEditorCache", row))
            self.assertEqual(m.record(), before)
            self.assertEqual(m.read(15, 15), 1)
        self.assertEqual(m.read(11, 6), 1)  # Run Turnaround started Off (even flag).

    def test_the_line_colors_legend_fills_the_overlay_pages_bottom_right_corner(self):
        # TM_SETTING_LINE_COLOR, by TMLine: double jump, full hop, short hop, dash, wavedash, drop.
        LINE_COLOR, LINE_DROP = 60, 5
        TARGETS, SH_COLOR, FH_COLOR = 53, 6, 7  # Target Practice's Hop Peak Lines colors.
        m = self.m
        open_editor(m, 1)
        m.call("TestEditorInput", 0, 0)  # Next idle frame re-hides the gaps.
        self.assertEqual(m.call("TestEditorHidden", 22), 1)  # A blank row above it.
        # Each line's name in its color: red, gray, sky blue, teal, lavender and blue by default.
        for row, (name, color) in enumerate((("Double Jump Lines", "Red"), ("Full Hop Lines", "Gray"),
                                             ("Short Hop Lines", "Sky Blue"), ("Dash Lines", "Teal"),
                                             ("Wavedash Lines", "Lavender"), ("Drop-Through Lines", "Blue")), 23):
            with self.subTest(row=row):
                self.assertEqual(editor_row(43 + row - 23), (1, row))
                self.assertEqual(m.call("TestEditorHidden", row), 0)
                self.assertEqual(m.call("TestEditorBoxHidden", row), 1)  # A color, not an On/Off.
                self.assertEqual(self.label(m, row, len(name) + 1), name + "\0")
                self.assertEqual(self.choice(m, row), color)
                palette = ["Off", "White", "Red", "Green", "Blue", "Yellow", "Cyan", "Magenta", "Orange", "Pink",
                           "Purple", "Teal", "Lime", "Gray", "Sky Blue", "Lavender"]
                self.assertEqual(m.call("TestEditorColor", row), m.call("OSD_PaletteColor", palette.index(color)))
                self.assertEqual([m.call("TestEditorScale100", row, axis) for axis in (0, 1)], [70, 90])
        # A steps forward through the colors and B back, with no Off, wrapping around.
        core = m.record()
        m.call("TestEditorInput", MENU_A, 23)
        self.assertEqual((m.call("Settings_Get", LINE_COLOR, 0), self.choice(m, 23)), (2, "Green"))
        self.assertEqual(m.call("TestEditorColor", 23), m.call("OSD_PaletteColor", 3))
        for _ in range(3): m.call("TestEditorInput", MENU_B, 23)
        self.assertEqual((m.call("Settings_Get", LINE_COLOR, 0), self.choice(m, 23)), (14, "Lavender"))
        m.call("TestEditorInput", MENU_A, 23)
        self.assertEqual((m.call("Settings_Get", LINE_COLOR, 0), self.choice(m, 23)), (0, "White"))
        # The drop's row the same way.
        m.call("TestEditorInput", MENU_A, 28)
        self.assertEqual((m.call("Settings_Get", LINE_COLOR, LINE_DROP), self.choice(m, 28)), (4, "Yellow"))
        self.assertEqual(m.call("TestEditorColor", 28), m.call("OSD_PaletteColor", 5))
        self.assertEqual(m.record(), core)  # The extension's, not the core record's.
        # It never toggles the hidden On/Off box, and the native exit save leaves it alone.
        m.call("TestEditorAnimate", 23)
        self.assertEqual(m.call("TestEditorCache", 23), 0)
        for row, native in enumerate(PHYSICAL):
            m.call("TestSettingsEditorWrite", native, 1 if row >= 23 else m.call("TestEditorCache", row))
        self.assertEqual((m.call("Settings_Get", LINE_COLOR, 0), m.call("Settings_Get", LINE_COLOR, LINE_DROP), m.record()),
                         (0, 4, core))
        # The hops' rows are Target Practice's colors, shared with Grabs-ercise's Jump Lines.
        m.call("TestEditorInput", MENU_A, 25)
        m.call("TestEditorInput", MENU_B, 24)
        self.assertEqual((m.call("Settings_Get", TARGETS, SH_COLOR), m.call("Settings_Get", TARGETS, FH_COLOR)), (14, 11))

    def test_page_switch_saves_the_pending_cursor_row_and_rebinds_rows(self):
        m = self.m
        master = editor_row(6)[1]
        m.call("TestEditorInit")
        m.call("TestEditorInput", MENU_L, 0)
        m.call("TestEditorInput", MENU_A, master)  # Not yet copied by the native animation.
        m.call("TestEditorInput", MENU_R, master)
        self.assertEqual(m.read(11, 0), 1)
        self.assertEqual(m.call("Settings_Get", EDITOR_PAGE, 0), 1)
        # Native end-of-entry state, busy input gate and Text recreation.
        self.assertEqual(m.call("TestEditorByte", 0x1F), 1)
        self.assertEqual(bytes(m.cpu.mem_read(0x804DB6A0 - 0x4AAC, 1)), b"\1")
        self.assertEqual([m.call("TestEditorTextPtr", c) for c in range(2)], [0, 0])
        m.write(11, 1, 1)
        m.call("TestEditorReload")
        self.assertEqual(self.label(m, 0, 23), "Hitbox Trails Very Fast")
        self.assertEqual(m.call("TestEditorCache", 0), 1)
        self.assertEqual(m.call("TestEditorHidden", 18), 1)  # The gap under Randall Timer Minimap.
        self.assertEqual(self.label(m, master, 19), "Drop-Through Lines\0")  # The legend takes the overrides' corner.
        # Exit saving through the native row hook now binds Global Overlays rows.
        m.call("TestSettingsEditorWrite", PHYSICAL[0], 0)
        self.assertEqual(m.read(11, 1), 0)
        self.assertEqual(m.read(11, 0), 1)
        # Reopening the menu always starts on Global OSDs.
        m.call("TestEditorInit")
        self.assertEqual(m.call("Settings_Get", EDITOR_PAGE, 0), 0)
        self.assertEqual(self.label(m, master, 8), "OVERRIDE")

    def choice(self, m, row, length=13):
        text = ''
        for i in range(length):
            c = m.call("TestEditorChoiceChar", row, i)
            if not c: break
            text += chr(c)
        return text

    def cell(self, slot):
        return self.m.call("Settings_Get", GRID_CELL, slot)

    def test_positions_page_reuses_page_one_rows_and_l_goes_back(self):
        m = self.m; open_editor(m, 2)
        self.assertEqual(m.call("Settings_Get", EDITOR_PAGE, 0), 2)
        wave = editor_row(0)[1]
        self.assertEqual(self.label(m, wave, 13), "Wavedash Info")
        self.assertEqual(self.choice(m, wave, 4), "Auto")
        self.assertEqual(self.label(m, 27, 20), "JC Shine (Fox/Falco)")
        self.assertEqual(self.label(m, 28, 17), "Reset All to Auto")
        self.assertEqual(self.choice(m, 28, 7), "Press A")
        self.assertEqual(m.call("TestEditorHidden", 26), 1)
        m.call("TestEditorInput", 0, 0)
        self.assertEqual(m.call("TestEditorBoxHidden", 28), 1)  # Reset All is an action, not a toggle.
        self.assertEqual(m.call("TestEditorBoxHidden", 27), 0)
        for button, page in ((MENU_R, 0), (MENU_R, 1), (MENU_R, 2), (MENU_L, 1), (MENU_L, 0)):
            m.call("TestEditorInput", button, 0); m.call("TestEditorReload")
            self.assertEqual(m.call("Settings_Get", EDITOR_PAGE, 0), page)

    def test_positions_step_to_free_cells_wrap_and_leave_core_settings_alone(self):
        m = self.m; core = m.record(); open_editor(m, 2)
        wave, lcancel = editor_row(0)[1], editor_row(1)[1]
        m.call("TestEditorInput", MENU_A, wave)
        self.assertEqual((self.cell(0), self.choice(m, wave, 5)), (1, "r1 c1"))
        m.call("TestEditorInput", MENU_A, lcancel)  # r1 c1 is taken: skip to r1 c2.
        self.assertEqual((self.cell(1), self.choice(m, lcancel, 5)), (2, "r1 c2"))
        m.call("TestEditorInput", MENU_B, lcancel)
        self.assertEqual((self.cell(1), self.choice(m, lcancel, 4)), (0, "Auto"))
        m.call("TestEditorInput", MENU_B, lcancel)  # B wraps from Auto to the last cell.
        self.assertEqual((self.cell(1), self.choice(m, lcancel, 5)), (30, "r6 c5"))
        m.call("TestEditorInput", MENU_A, lcancel)
        for _ in range(7): m.call("TestEditorInput", MENU_A, lcancel)
        self.assertEqual((self.cell(1), self.choice(m, lcancel, 5)), (8, "r2 c3"))
        m.call("TestEditorInput", MENU_A, 27)
        self.assertEqual(self.cell(JC_SLOT), 2)  # JC Shine has its own cell.
        self.assertEqual(m.record(), core)

    def test_positions_rows_mirror_on_off_and_the_native_exit_changes_nothing(self):
        m = self.m
        m.write(14, 0, 0); m.write(14, 20, 6); m.write(14, 8, 3)
        open_editor(m, 2)
        ff, wave = editor_row(20)[1], editor_row(0)[1]
        self.assertEqual([m.call("TestEditorCache", row) for row in (ff, wave, 27, 28)], [1, 0, 1, 0])
        self.assertEqual(m.call("TestEditorColor", ff), m.call("OSD_PaletteColor", 6))
        self.assertEqual(m.call("TestEditorColor", wave), 0xB4B4B4FF)
        self.assertEqual(m.call("TestEditorColor", 27), m.call("OSD_PaletteColor", 3))
        m.call("TestEditorInput", MENU_A, wave)
        self.assertEqual(bytes(m.cpu.mem_read(0x804A04F4, 1)), b"\0")  # No native toggle.
        m.call("TestEditorInput", MENU_A, ff)
        self.assertEqual(bytes(m.cpu.mem_read(0x804A04F4, 1)), b"\1")
        before = m.record(); cells = [self.cell(slot) for slot in range(22)]
        for row, native in enumerate(PHYSICAL):
            m.call("TestSettingsEditorWrite", native, m.call("TestEditorCache", row))
        self.assertEqual(m.record(), before)
        self.assertEqual([self.cell(slot) for slot in range(22)], cells)
        self.assertEqual((m.call("Settings_Get", 14, 20), m.call("Settings_Get", 14, 0)), (6, 0))

    def test_reset_all_needs_a_second_a_and_cancels_when_the_cursor_leaves(self):
        m = self.m
        for slot, cell in ((0, 1), (JC_SLOT, 7)): m.call("Settings_Set", GRID_CELL, slot, cell)
        open_editor(m, 2)
        m.call("TestEditorInput", MENU_A, 28)
        self.assertEqual(self.choice(m, 28), "Press A Again")
        m.call("TestEditorInput", 0, 3)  # The cursor moved to another row.
        self.assertEqual(self.choice(m, 28), "Press A")
        m.call("TestEditorInput", MENU_A, 28); m.call("TestEditorInput", MENU_B, 28)  # B cancels.
        self.assertEqual((self.cell(0), self.cell(JC_SLOT)), (1, 7))
        m.call("TestEditorInput", MENU_A, 28); m.call("TestEditorInput", MENU_A, 28)
        self.assertEqual([self.cell(slot) for slot in range(22)], [0] * 22)
        self.assertEqual((self.choice(m, editor_row(0)[1], 4), self.choice(m, 27, 4), self.choice(m, 28)), ("Auto", "Auto", "Press A"))


def event_exports(dat_path):
    """An event DAT's evFunction exports: index -> code offset."""
    dat = dat_path.read_bytes()
    _, size, relocs, roots, refs = struct.unpack_from('>5I', dat)
    nodes = 32 + size + relocs * 4; strings = nodes + (roots + refs) * 8
    for i in range(roots):
        at, name = struct.unpack_from('>II', dat, nodes + i * 8)
        if dat[strings+name:].split(b'\0', 1)[0] == b'evFunction':
            _, _, _, exports, count, _ = struct.unpack_from('>6I', dat, 32+at)
            return dict(struct.unpack_from('>II', dat, 32+exports+i*8) for i in range(count))


class SweetspotCameraTests(unittest.TestCase):
    dat_path = ROOT / 'build/sweetspot-reset-test.dat'
    dat_root = b'evFunction'
    stage = 0x8049E6C8

    def setUp(self):
        from unicorn import UC_HOOK_CODE
        RelocatedDATSettingsTests.setUp(self)
        m = self.m; m.init(); m.call('TestTrailInit')
        exported = event_exports(self.dat_path)
        m.symbols['DAT_InitSweetspot'] = self.base + exported[0]
        menu = self.word(self.base + exported[3])
        self.assertEqual(m.cpu.mem_read(menu+4, 1)[0], 9)
        self.options = options = self.word(menu+8)
        self.row = options + 4 * 44  # Knockback, Success Criteria, Marth and Line Guides come first.
        self.assertEqual(self.text(self.word(self.row+12)), 'Camera')
        self.assertEqual(struct.unpack('>H', m.cpu.mem_read(self.row+4, 2))[0], 2)
        names = self.word(self.row+32)
        self.assertEqual([self.text(self.word(names+i*4)) for i in range(2)], ['Normal', 'Zoomed Out'])
        m.symbols['DAT_ChangeCamera'] = self.word(self.row+36)
        # Nonzero camera offsets, tilt, blast zones and unrelated stage fields
        # must survive both modes and the scene cleanup callback byte for byte.
        m.cpu.mem_write(self.stage, struct.pack('>33f', *range(1, 34)))
        for at, value in ((0, -160), (4, 160), (8, 110), (12, -60), (0x34, 150), (0x38, 400)):
            m.cpu.mem_write(self.stage+at, struct.pack('>f', value))
        self.original = bytes(m.cpu.mem_read(self.stage, 0x84))
        link = (ROOT/'MexTK/melee.link').read_text().splitlines()
        natives = {int(next(line.split(':')[0] for line in link if line.endswith(':'+name)), 16): name
                   for name in ('Match_SetNormalCamera', 'Match_CorrectCamera', 'Stage_GetExternalID',
                                'Stage_GetLeftOfLineCoordinates', 'Stage_GetRightOfLineCoordinates',
                                'GObj_Create', 'GObj_AddGXLink', 'GObj_AddUserData')}
        self.corrected = []
        self.cleanup = None
        def dependencies(cpu, address, size, user):
            name = natives.get(address)
            if not name: return
            if name == 'Stage_GetExternalID': cpu.reg_write(gpr(3), 32)
            elif name == 'GObj_Create': cpu.reg_write(gpr(3), 0x8040D000)
            elif name == 'GObj_AddUserData':
                self.cleanup = cpu.reg_read(gpr(5))
                self.cleanup_data = cpu.reg_read(gpr(6))
            elif name == 'Match_CorrectCamera':
                self.corrected.append(bytes(cpu.mem_read(self.stage, 0x84)))
            cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))
        self.hook = m.cpu.hook_add(UC_HOOK_CODE, dependencies)

    def tearDown(self): self.m.cpu.hook_del(self.hook)
    def word(self, address): return struct.unpack('>I', self.m.cpu.mem_read(address, 4))[0]
    def text(self, address): return bytes(self.m.cpu.mem_read(address, 80)).split(b'\0', 1)[0].decode()

    def expected_zoom(self):
        expected = bytearray(self.original)
        for at, delta in ((0, -80), (4, 80), (8, 40), (12, -40)):
            struct.pack_into('>f', expected, at, struct.unpack_from('>f', expected, at)[0]+delta)
        for at in (0x34, 0x38):
            struct.pack_into('>f', expected, at, struct.unpack_from('>f', expected, at)[0]*1.5)
        return bytes(expected)

    def test_normal_default_and_repeated_menu_changes_restore_exact_camera(self):
        m = self.m; before = m.record()
        m.call('DAT_InitSweetspot', 0)
        self.assertEqual(self.corrected[-1], self.original)
        self.assertEqual(m.record(), before)
        self.assertEqual(m.call('TestDirty'), 0)
        for choice in (1, 1, 0, 1, 0):
            m.cpu.mem_write(self.row+6, struct.pack('>h', choice))
            m.call('DAT_ChangeCamera', 0, choice)
            self.assertEqual(self.corrected[-1], self.expected_zoom() if choice else self.original)
            self.assertEqual(m.call('Settings_Get', 32, 0), choice)
            expected = bytearray(before); expected[43] |= choice << 7
            self.assertEqual(m.record(), bytes(expected))

    def test_saved_zoom_initializes_both_menu_values_and_cleanup_restores_stage(self):
        m = self.m; m.write(32, 0, 1); saved = m.record()
        m.call('DAT_InitSweetspot', 0)
        self.assertEqual(bytes(m.cpu.mem_read(self.row+6, 4)), struct.pack('>2h', 1, 1))
        self.assertEqual(self.corrected[-1], self.expected_zoom())
        self.assertEqual(m.record(), saved)
        self.assertEqual(m.call('TestDirty'), 0)
        self.assertIsNotNone(self.cleanup)
        m.symbols['DAT_CleanupCamera'] = self.cleanup
        m.call('DAT_CleanupCamera', self.cleanup_data)
        self.assertEqual(bytes(m.cpu.mem_read(self.stage, 0x84)), self.original)
        self.assertEqual(m.record(), saved)
        m.call('DAT_InitSweetspot', 0)  # Re-entering cannot compound the zoom.
        self.assertEqual(self.corrected[-1], self.expected_zoom())

    def test_change_stage_row_lists_the_legal_stages_with_this_one_greyed_out(self):
        m = self.m; row = self.row + 2 * 44
        self.assertEqual(self.text(self.word(row+12)), 'Change Stage')
        self.assertEqual(m.cpu.mem_read(row, 1)[0], 0)  # OPTKIND_MENU
        stages = self.word(row+32)
        m.call('DAT_InitSweetspot', 0)  # On Final Destination.
        self.assertEqual(self.text(self.word(stages)), 'Change Stage')
        self.assertEqual(bytes(m.cpu.mem_read(stages+4, 3)), bytes((6, 0, 1)))  # Six rows; cursor skips FD.
        options = self.word(stages+8)
        self.assertEqual([self.text(self.word(options + i*44 + 12)) for i in range(6)],
                         ['Final Destination', 'Battlefield', 'Dream Land', "Yoshi's Story",
                          'Fountain of Dreams', 'Pokemon Stadium'])
        self.assertEqual([m.cpu.mem_read(options + i*44 + 1, 1)[0] for i in range(6)], [1, 0, 0, 0, 0, 0])
        self.assertEqual(self.text(self.word(options + 32)), 'Current')

    def test_double_jump_indicator_defaults_off_and_saves_only_its_extension_bit(self):
        m = self.m; row = self.row + 44
        self.assertEqual(self.text(self.word(row+12)), 'Double-Jump Height Indicator')
        before = m.record()
        m.call('DAT_InitSweetspot', 0)
        self.assertEqual(bytes(m.cpu.mem_read(row+6, 4)), struct.pack('>2h', 0, 0))
        m.symbols['DAT_ChangeDoubleJump'] = self.word(row+36)
        for choice in (1, 0, 1):
            m.cpu.mem_write(row+6, struct.pack('>h', choice))
            m.call('DAT_ChangeDoubleJump', 0, choice)
            self.assertEqual(m.call('Settings_Get', 40, 0), choice)
            self.assertEqual(m.call('Settings_Get', 25, 0), 1)  # Line guides keep their own bit.
            self.assertEqual(m.call('Settings_Get', 32, 0), 0)  # So does the camera.
        self.assertEqual(m.record(), before)  # The core record has no room; it lives in TYEX.
        m.call('DAT_InitSweetspot', 0)
        self.assertEqual(bytes(m.cpu.mem_read(row+6, 4)), struct.pack('>2h', 1, 1))

    def test_knockback_and_success_criteria_default_first_and_save_only_their_extension_bits(self):
        m = self.m
        knockback, success = self.options, self.options + 44
        rows = ((knockback, 'Knockback', ['Random', 'Above, Close', 'Above, Far', 'Level, Close',
                 'Level, Far', 'Below, Close', 'Below, Far', 'Random Preset']),
                (success, 'Success Criteria', ['Sweetspot', 'Sweetspot + Ledgedash']))
        for row, name, values in rows:
            self.assertEqual(self.text(self.word(row+12)), name)
            self.assertEqual(struct.unpack('>H', m.cpu.mem_read(row+4, 2))[0], len(values))
            names = self.word(row+32)
            self.assertEqual([self.text(self.word(names+i*4)) for i in range(len(values))], values)
        before = m.record()
        m.call('DAT_InitSweetspot', 0)
        for row, _, _ in rows:
            self.assertEqual(bytes(m.cpu.mem_read(row+6, 4)), struct.pack('>2h', 0, 0))
        m.symbols['DAT_ChangeKnockback'] = self.word(knockback+36)
        m.symbols['DAT_ChangeSuccess'] = self.word(success+36)
        for choice in (7, 1, 6):
            m.call('DAT_ChangeKnockback', 0, choice)
            self.assertEqual(m.call('Settings_Get', 41, 1), choice)
            self.assertEqual(m.call('Settings_Get', 41, 0), 0)  # Success keeps its own bit.
        m.call('DAT_ChangeSuccess', 0, 1)
        self.assertEqual([m.call('Settings_Get', 41, i) for i in range(2)], [1, 6])
        self.assertEqual([m.call('Settings_Get', *key) for key in ((40, 0), (25, 0), (32, 0))], [0, 1, 0])
        self.assertEqual(m.record(), before)  # Both live in TYEX.
        m.call('DAT_InitSweetspot', 0)
        self.assertEqual(bytes(m.cpu.mem_read(knockback+6, 4)), struct.pack('>2h', 6, 6))
        self.assertEqual(bytes(m.cpu.mem_read(success+6, 4)), struct.pack('>2h', 1, 1))

    def test_marth_defaults_to_down_tilt_and_saves_only_its_extension_bit(self):
        m = self.m; row = self.options + 2 * 44
        self.assertEqual(self.text(self.word(row+12)), 'Marth')
        self.assertEqual(struct.unpack('>H', m.cpu.mem_read(row+4, 2))[0], 2)
        names = self.word(row+32)
        self.assertEqual([self.text(self.word(names+i*4)) for i in range(2)], ['Down Tilt', 'Off'])
        before = m.record()
        m.call('DAT_InitSweetspot', 0)
        self.assertEqual(bytes(m.cpu.mem_read(row+6, 4)), struct.pack('>2h', 0, 0))
        m.symbols['DAT_ChangeMarth'] = self.word(row+36)
        extension = 0x8045A6C0 + 0x1AE0
        m.call('DAT_ChangeMarth', 0, 1)
        snapshot = bytes(m.cpu.mem_read(extension, 80))
        for choice in (0, 1, 0, 1):
            m.call('DAT_ChangeMarth', 0, choice)
            self.assertEqual(m.call('Settings_Get', 41, 2), choice)
            after = bytes(m.cpu.mem_read(extension, 80))
            self.assertEqual(after[75] >> 7, choice)  # Word 72 bit 31,
            self.assertEqual(after[:75], snapshot[:75])  # and nothing else.
            self.assertEqual((after[75] & 0x7F, after[76:]), (snapshot[75] & 0x7F, snapshot[76:]))
        self.assertEqual([m.call('Settings_Get', 41, i) for i in range(2)], [0, 0])  # Success, Knockback.
        self.assertEqual(m.record(), before)  # It lives in TYEX.
        m.call('DAT_InitSweetspot', 0)
        self.assertEqual(bytes(m.cpu.mem_read(row+6, 4)), struct.pack('>2h', 1, 1))


class EventMenuSaveTests:
    """Run an event's compiled Event_Init and menu callbacks: each saved row is
    written to its TYEX bits as it changes, and Event_Init shows the saved
    choices. Subclasses give the DAT, the setting field and the saved rows
    (name, number of values, default), which come first in the menu."""
    dat_root = b'evFunction'
    extension = 0x8045A6C0 + 0x1AE0
    natives = ('Match_SetNormalCamera', 'Match_CorrectCamera', 'Stage_GetExternalID',
               'Stage_GetLeftOfLineCoordinates', 'Stage_GetRightOfLineCoordinates', 'Stage_GetBlastzoneBottom',
               'CameraSubject_Alloc', 'GObj_Create', 'GObj_AddGXLink', 'GObj_AddUserData')
    returns_null = ()  # Natives that return a pointer the event checks, like Text_CreateText.

    def setUp(self):
        from unicorn import UC_HOOK_CODE
        RelocatedDATSettingsTests.setUp(self)
        m = self.m; m.init(); m.call('TestTrailInit')
        exported = event_exports(self.dat_path)
        m.symbols['DAT_EventInit'] = self.base + exported[0]
        options = self.word(self.word(self.base + exported[3]) + 8)
        self.rows = [options + i * 44 for i in range(len(self.saved))]
        for row, (name, count, _) in zip(self.rows, self.saved):
            self.assertEqual(self.text(self.word(row+12)), name)
            toggle = m.cpu.mem_read(row, 1)[0] == 5  # OPTKIND_TOGGLE has no value count.
            self.assertEqual(struct.unpack('>H', m.cpu.mem_read(row+4, 2))[0], 0 if toggle else count, name)
        link = (ROOT/'MexTK/melee.link').read_text().splitlines()
        natives = {int(next(line.split(':')[0] for line in link if line.endswith(':'+name)), 16): name
                   for name in self.natives}
        def dependencies(cpu, address, size, user):
            name = natives.get(address)
            if not name: return
            if name == 'Stage_GetExternalID': cpu.reg_write(gpr(3), 32)
            elif name in ('GObj_Create', 'CameraSubject_Alloc'): cpu.reg_write(gpr(3), 0x8040D000)
            elif name in self.returns_null: cpu.reg_write(gpr(3), 0)
            cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))
        self.hook = m.cpu.hook_add(UC_HOOK_CODE, dependencies)

    def tearDown(self): self.m.cpu.hook_del(self.hook)
    def word(self, address): return struct.unpack('>I', self.m.cpu.mem_read(address, 4))[0]
    def text(self, address): return bytes(self.m.cpu.mem_read(address, 80)).split(b'\0', 1)[0].decode()
    def shown(self): return [struct.unpack('>2h', self.m.cpu.mem_read(row+6, 4)) for row in self.rows]
    indices = None  # Each saved row's preference index, when the menu's order isn't the enum's.
    def saved_values(self):
        return [self.m.call('Settings_Get', self.field, i) for i in self.indices or range(len(self.saved))]

    def change(self, index, value):
        row = self.rows[index]
        self.m.cpu.mem_write(row+6, struct.pack('>2h', value, self.shown()[index][0]))
        self.m.symbols['DAT_Change'] = self.word(row+36)
        self.m.call('DAT_Change', 0, value)

    def test_defaults_show_without_a_saved_record_and_init_writes_nothing(self):
        m = self.m
        core, extension = m.record(), bytes(m.cpu.mem_read(self.extension, 88))
        m.call('DAT_EventInit', 0)
        self.assertEqual(self.shown(), [(default, default) for _, _, default in self.saved])
        self.assertEqual((m.record(), bytes(m.cpu.mem_read(self.extension, 88))), (core, extension))
        self.assertEqual(m.call('TestDirty'), 0)

    def test_each_row_saves_as_it_changes_and_init_shows_the_saved_choices(self):
        m = self.m
        core = m.record()
        m.call('DAT_EventInit', 0)
        chosen = [default for _, _, default in self.saved]
        for index, (name, count, default) in enumerate(self.saved):
            for value in list(range(count)) + [(default + 1) % count]:
                self.change(index, value)
                chosen[index] = value
                self.assertEqual(self.saved_values(), chosen, name)
        self.assertEqual(m.record(), core)  # Both events live in TYEX,
        self.assertEqual(bytes(m.cpu.mem_read(self.extension, 6)), b'TYEX\x1D\x54')  # on the card itself (version 29).
        for row, (_, _, default) in zip(self.rows, self.saved):
            m.cpu.mem_write(row+6, struct.pack('>2h', default, default))
        m.call('DAT_EventInit', 0)
        self.assertEqual(self.shown(), [(value, value) for value in chosen])


class GrabPunishSaveTests(EventMenuSaveTests, unittest.TestCase):
    dat_path = ROOT / 'build/grabpunish-test.dat'
    field = 42  # TM_SETTING_GRAB_PUNISH
    saved = (('Grab Location', 8, 0), ('Your Location', 8, 0), ('Enemy Percent', 11, 3), ('Teammate Percent', 11, 0),
             ('CPU Mashing', 6, 2), ('Mash Out Release', 3, 0), ('Teammate Facing', 3, 0), ('Release Hit = Success', 2, 1))
    indices = (0, 1, 2, 3, 4, 11, 5, 6)  # Mash Out Release (T11) is appended to TMGrabPunishPreference.


class PassingSaveTests(EventMenuSaveTests, unittest.TestCase):
    dat_path = ROOT / 'build/passing-test.dat'
    field = 48  # TM_SETTING_PASSING
    saved = (('Teammate Aerial', 5, 2), ('Enemy Percent', 21, 4), ('Percent Mode', 2, 0),
             ('Reset If Hitstun Ends', 2, 0), ('Distance', 5, 2), ('Your Side', 3, 0), ('Your Facing', 2, 0))
    natives = EventMenuSaveTests.natives + ('Text_CreateCanvas', 'Text_CreateText', 'Text_AddSubtext',
                                            'Text_SetColor', 'Text_SetScale', 'GObj_AddProc', 'memset')
    returns_null = ('Text_CreateText',)  # No HUD, as before a match has its text canvases.


class CoopPassingSaveTests(EventMenuSaveTests, unittest.TestCase):
    """Passing Practice Co-op's first four rows are Passing Practice CPU Partner's own (field 48,
    TMPassingPreference 1-4), and the rest its own field's."""
    dat_path = ROOT / 'build/cooppassing-test.dat'
    field = 56  # TM_SETTING_COOP_PASSING
    saved = (('Enemy Percent', 21, 4), ('Percent Mode', 2, 0), ('Reset If Hitstun Ends', 2, 0), ('Distance', 5, 2),
             ('P1 Side', 3, 0), ('P1 Facing', 2, 0), ('P2 Facing', 2, 0), ('Enemy Spot', 5, 2),
             ('Enemy Height', 4, 0), ('Friendly Fire', 2, 1))
    natives = EventMenuSaveTests.natives + ('Text_CreateCanvas', 'Text_CreateText', 'Text_AddSubtext',
                                            'Text_SetColor', 'Text_SetScale', 'memset')
    returns_null = ('Text_CreateText',)  # No HUD, as before a match has its text canvases.

    def saved_values(self):
        get = lambda field, index: self.m.call('Settings_Get', field, index)
        return [get(48, i) for i in (1, 2, 3, 4)] + [get(self.field, i) for i in range(6)]


class EscapeSamusSaveTests(EventMenuSaveTests, unittest.TestCase):
    dat_path = ROOT / 'build/escapesamus-test.dat'
    field = 49  # TM_SETTING_ESCAPE_SAMUS
    saved = (('Your Position', 3, 0), ('Distance', 4, 1), ('Samus Side', 3, 0), ('Your Percent', 21, 0), ('Goal', 2, 0))
    natives = EventMenuSaveTests.natives + ('GObj_AddProc',)


class EscapeICSaveTests(EventMenuSaveTests, unittest.TestCase):
    dat_path = ROOT / 'build/escapeic-test.dat'
    field = 50  # TM_SETTING_ESCAPE_IC
    # Handoff Precision (T11) is the global flags word's byte 3 bits 0-1, not the record's.
    saved = (('Your Percent', 21, 0), ('Handoff', 2, 0), ('Handoff Precision', 4, 0))
    natives = EventMenuSaveTests.natives + ('GObj_AddProc',)

    def test_handoff_precision_saves_in_the_global_flags_word(self):
        m = self.m
        flags = self.extension - 32 - 4  # Below the event name colors.
        m.call('DAT_EventInit', 0)
        m.call('Settings_Set', 11, 12, 0)  # Makes the extension record.
        core, record = m.record(), bytes(m.cpu.mem_read(self.extension, 92))
        self.change(2, 3)  # Sloppy.
        self.assertEqual((self.saved_values()[2], m.cpu.mem_read(flags + 3, 1)[0]), (3, 3))
        self.assertEqual((m.record(), bytes(m.cpu.mem_read(self.extension, 92))), (core, record))  # Neither record.

    def test_actionable_flash_saves_in_the_core_record(self):
        m = self.m
        m.call('DAT_EventInit', 0)
        flash = self.rows[0] + 132  # Row 3, after Your Percent, Handoff and Handoff Precision.
        self.assertEqual(self.text(self.word(flash+12)), 'Actionable Flash')
        self.assertEqual(struct.unpack('>2h', m.cpu.mem_read(flash+6, 4)), (1, 1))  # On by default.
        extension = bytes(m.cpu.mem_read(self.extension, 88))
        m.cpu.mem_write(flash+6, struct.pack('>2h', 0, 1))
        m.symbols['DAT_Change'] = self.word(flash+36)
        m.call('DAT_Change', 0, 0)
        self.assertEqual((m.call('Settings_Get', 52, 0), m.record()[37] & 0x80), (0, 0x80))
        self.assertEqual(bytes(m.cpu.mem_read(self.extension, 88)), extension)  # Not in TYEX.
        m.cpu.mem_write(flash+6, struct.pack('>2h', 1, 1))
        m.call('DAT_EventInit', 0)
        self.assertEqual(struct.unpack('>2h', m.cpu.mem_read(flash+6, 4)), (0, 0))

    def test_escape_di_saves_in_the_global_flags_word(self):
        m = self.m
        ESCAPE_IC_DI = 20  # TM_FLAG_ESCAPE_IC_DI, field 11's index: the global flags word's byte 0 bit 2.
        flags = self.extension - 32 - 4  # Below the event name colors.
        m.call('DAT_EventInit', 0)
        di = self.rows[0] + 176  # Row 4, after Actionable Flash.
        self.assertEqual(self.text(self.word(di+12)), 'Escape DI')
        self.assertEqual(struct.unpack('>2h', m.cpu.mem_read(di+6, 4)), (0, 0))  # Off by default.
        m.call('Settings_Set', 11, 12, 0)  # Makes the extension record.
        core, record = m.record(), bytes(m.cpu.mem_read(self.extension, 92))
        m.cpu.mem_write(di+6, struct.pack('>2h', 1, 0))
        m.symbols['DAT_Change'] = self.word(di+36)
        m.call('DAT_Change', 0, 1)
        self.assertEqual((m.call('Settings_Get', 11, ESCAPE_IC_DI), m.cpu.mem_read(flags, 1)[0]), (1, 0x04))
        self.assertEqual((m.record(), bytes(m.cpu.mem_read(self.extension, 92))), (core, record))  # Neither record.
        m.cpu.mem_write(di+6, struct.pack('>2h', 0, 0))
        m.call('DAT_EventInit', 0)
        self.assertEqual(struct.unpack('>2h', m.cpu.mem_read(di+6, 4)), (1, 1))


class UpBSweetspotSaveTests(EventMenuSaveTests, unittest.TestCase):
    dat_path = ROOT / 'build/upbsweetspot-test.dat'
    field = 43  # TM_SETTING_UPB_SWEETSPOT
    saved = (('Enable Line Guides', 2, 1), ('B0XX Angles', 2, 0), ('Landing Line', 2, 0), ('Marth', 3, 0),
             ('Camera', 2, 0))
    indices = (0, 1, 4, 2, 3)  # Landing Line was appended to TMUpBSweetspotPreference.


class SweetspotDoubleJumpDrawTests(unittest.TestCase):
    """Run the event's compiled Draw_Lines for a vanilla Fox or Falco on Final
    Destination and read the Double-Jump Height Indicator back from the GX FIFO."""
    dat_path, dat_root, stage = SweetspotCameraTests.dat_path, SweetspotCameraTests.dat_root, SweetspotCameraTests.stage
    word, text = SweetspotCameraTests.word, SweetspotCameraTests.text
    GFX, LEDGE, TARGET = 0x80004100, 85.5657, 2.5
    # Full side-B, platform half-width, depth, color: the numbers
    # scripts/sweetspot_dj_platforms.py prints, as in tests/test_dj_height_gecko.py.
    SPACIES = {0: (83.740, 10.573, 57.537, (0xff, 0x8c, 0x00, 0xff)),
               1: (77.080, 12.340, 59.278, (0x30, 0xc8, 0xff, 0xff))}

    def setUp(self):
        from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
        SweetspotCameraTests.setUp(self)
        m = self.m
        m.cpu.mem_map(0xCC000000, 0x10000)
        m.call('TestEventGFX', self.GFX)
        fighter = m.call('TestCueObject', 0)
        self.starts, self.fifo, self.draw = [], [], None
        def natives(cpu, address, size, user):
            if address == 0x8039069C: self.draw = cpu.reg_read(gpr(4))  # GObj_AddGXLink
            elif address in (0x80053ECC, 0x80053DA4):  # Stage_GetLeft/RightOfLineCoordinates
                x = self.LEDGE if address == 0x80053DA4 else -self.LEDGE
                cpu.mem_write(cpu.reg_read(gpr(4)), struct.pack('>3f', x, 0, 0))
            elif address in (0x80034110, 0x8036A288, 0x80368458, self.GFX):
                if address == 0x80034110: cpu.reg_write(gpr(3), fighter)  # Fighter_GetGObj
                if address == self.GFX:
                    count, params = cpu.reg_read(gpr(3)) & 0xFFFF, bytes(cpu.mem_read(cpu.reg_read(gpr(4)), 2))
                    self.starts.append((count, *params))
                cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))
        def fifo(cpu, access, address, size, value, user):
            self.fifo.append((size, value & ((1 << 8 * size) - 1)))
        self.hooks = [m.cpu.hook_add(UC_HOOK_CODE, natives),
                      m.cpu.hook_add(UC_HOOK_MEM_WRITE, fifo, begin=0xCC008000, end=0xCC008003)]

    def tearDown(self):
        SweetspotCameraTests.tearDown(self)
        for hook in self.hooks: self.m.cpu.hook_del(hook)

    def run_draw(self, falco, guides, indicator):
        m = self.m
        m.call('TestCueSpacie', 0, falco)
        m.call('Settings_Set', 25, 0, guides)
        m.call('Settings_Set', 40, 0, indicator)
        m.call('DAT_InitSweetspot', 0)
        m.symbols['DAT_DrawLines'] = self.draw
        self.starts, self.fifo = [], []
        m.call('DAT_DrawLines')

    def vertices(self):
        """FIFO writes as (x, y, z, (r, g, b, a)): three floats, four color bytes."""
        vertices, writes = [], list(self.fifo)
        while writes:
            position, color, writes = writes[:3], writes[3:7], writes[7:]
            self.assertEqual([size for size, _ in position + color], [4, 4, 4, 1, 1, 1, 1])
            floats = struct.unpack('>3f', struct.pack('>3I', *(value for _, value in position)))
            vertices.append((*floats, tuple(value for _, value in color)))
        return vertices

    def expected(self, falco):
        """Under each ledge, the platform and then the X."""
        full, width, depth, color = self.SPACIES[falco]
        vertices, t = [], self.TARGET
        for x, offstage in ((-self.LEDGE, -1), (self.LEDGE, 1)):
            x += offstage * full
            vertices += [(x + dx, dy, 0, color) for dx, dy in
                         ((-width, -depth), (width, -depth), (-t, -t), (t, t), (-t, t), (t, -t))]
        return vertices

    def assertVertices(self, actual, expected):
        self.assertEqual(len(actual), len(expected))
        for got, want in zip(actual, expected):
            self.assertAlmostEqual(got[0], want[0], places=3)
            self.assertAlmostEqual(got[1], want[1], places=3)
            self.assertEqual(got[2:], want[2:])

    def test_fox_and_falco_lines_match_the_iso_numbers(self):
        for falco in (0, 1):
            with self.subTest(falco=falco):
                self.run_draw(falco, guides=0, indicator=1)
                self.assertEqual(self.starts, [(12, 0xA8, 16)])  # GX_LINES, width 16.
                self.assertVertices(self.vertices(), self.expected(falco))

    def test_indicator_draws_over_the_line_guides_and_only_when_on(self):
        self.run_draw(0, guides=1, indicator=1)
        self.assertGreater(len(self.starts), 1)  # The guides come first,
        self.assertEqual(self.starts[-1], (12, 0xA8, 16))  # so the X is on top.
        self.assertVertices(self.vertices()[-12:], self.expected(0))
        self.run_draw(0, guides=1, indicator=0)
        self.assertGreater(len(self.starts), 1)
        self.assertNotIn(self.SPACIES[0][3], [vertex[3] for vertex in self.vertices()])
        self.run_draw(1, guides=0, indicator=0)
        self.assertEqual((self.starts, self.fifo), ([], []))


class SweetspotResetTests(unittest.TestCase):
    dat_path = ROOT / 'build/sweetspot-reset-test.dat'
    dat_root = b'evFunction'

    def setUp(self):
        from unicorn import UC_HOOK_CODE
        RelocatedDATSettingsTests.setUp(self)
        m = self.m
        m.init()
        m.call('TestCueInit')
        self.human, self.cpu_data = m.call('TestCueData', 0), m.call('TestCueData', 2)
        objects = (m.call('TestCueObject', 0), m.call('TestCueObject', 2))
        context = 0x80409000
        m.cpu.mem_write(0x803D7054, struct.pack('>I', context))
        m.cpu.mem_write(context + 0x14, struct.pack('>I', 2))
        # Bind the repositioning routine while executing the actual optimized
        # event state machine, countdown and unfreeze calls in its relocated DAT.
        start = m.symbols['DAT_SweetspotThink']
        for pc in range(start, start + 256, 4):
            word = struct.unpack('>I', m.cpu.mem_read(pc, 4))[0]
            if word & 0xFC000003 == 0x48000001:
                delta = word & 0x03FFFFFC
                if delta & 0x02000000: delta -= 0x04000000
                self.reset = pc + delta
                break
        self.resets, self.speeds = [], []
        sfx = int(next(line.split(':')[0] for line in (ROOT/'MexTK/melee.link').read_text().splitlines()
                       if line.endswith(':SFX_Play')), 16)
        def dependencies(cpu, address, size, user):
            if address == self.reset: self.resets.append(cpu.reg_read(gpr(3)))
            elif address == 0x80034110: cpu.reg_write(gpr(3), objects[cpu.reg_read(gpr(3))])
            elif address == 0x8006F190:
                self.speeds.append(struct.unpack('>d', struct.pack('>Q', cpu.reg_read(reg.UC_PPC_REG_FPR1)))[0])
            elif address not in (0x800B4A78, sfx): return
            cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))
        self.hook = m.cpu.hook_add(UC_HOOK_CODE, dependencies)
        m.call('TestCueState', 2, 14, 0, 40, 100)

    def tearDown(self): self.m.cpu.hook_del(self.hook)

    def step(self, state, air=1):
        self.m.call('TestCueState', 0, state, 0, 40, 100)
        self.m.cpu.mem_write(self.human + 0xE0, struct.pack('>I', air))
        self.m.call('DAT_SweetspotThink', 0)

    def attempt(self, frozen):
        self.step(350)
        if frozen:
            self.step(351)
            self.m.call('TestCueState', 2, 57, 7, 40, 100)
            self.step(352)
            self.assertEqual(self.speeds[-1], 0)

    def test_landing_resets_once_before_or_after_marth_freezes(self):
        for landing in (42, 43, 347, 348, 349):
            for frozen in (False, True):
                with self.subTest(landing=landing, frozen=frozen):
                    self.tearDown(); self.setUp()
                    self.attempt(frozen)
                    self.step(landing, 0)
                    self.assertEqual(self.speeds[-1], 1)
                    for frame in range(29):
                        self.step(landing, 0)
                        self.assertEqual(self.resets, [])
                    self.step(landing, 0)
                    self.assertEqual(self.resets, [2])

    def test_ledge_delay_and_death_reset_are_preserved(self):
        self.attempt(True)
        self.step(252)
        self.assertEqual(self.speeds[-1], 1)
        for frame in range(59):
            self.step(43, 0)  # Landing cannot replace an already scheduled ledge reset.
            self.assertEqual(self.resets, [])
        self.step(43, 0)
        self.assertEqual(self.resets, [2])
        self.tearDown(); self.setUp()
        self.attempt(True)
        self.m.call('TestCueSpawn', 0, 1, 1)
        self.step(352)
        self.assertEqual(self.resets, [2])  # Death still resets immediately.

    def test_landing_without_side_b_and_airborne_special_do_not_reset(self):
        for frame in range(35): self.step(43, 0)
        self.assertEqual(self.resets, [])
        self.attempt(False)
        for frame in range(35): self.step(349, 1)
        self.assertEqual(self.resets, [])

    def marth(self, value):
        """Choose the Marth row's value, the menu's third row: 0 Down Tilt, 1 Off."""
        menu = struct.unpack('>I', self.m.cpu.mem_read(self.base + event_exports(self.dat_path)[3], 4))[0]
        options = struct.unpack('>I', self.m.cpu.mem_read(menu + 8, 4))[0]
        self.m.cpu.mem_write(options + 2 * 44 + 6, struct.pack('>h', value))

    def side_b_inputs(self):
        """Step into side-B and return the CPU's held buttons and stick Y."""
        self.step(350)
        self.m.cpu.mem_write(self.cpu_data + 0x1A88, bytes(6))  # FighterData.cpu: held, sticks.
        self.step(351)
        held = struct.unpack('>I', self.m.cpu.mem_read(self.cpu_data + 0x1A88, 4))[0]
        return held, struct.unpack('>b', self.m.cpu.mem_read(self.cpu_data + 0x1A8D, 1))[0]

    def test_marth_down_tilts_on_your_side_b_by_default(self):
        self.assertEqual(self.side_b_inputs(), (0x100, -38))  # A with the stick tilted down.

    def test_marth_off_never_down_tilts_and_a_ledge_grab_still_counts(self):
        self.marth(1)
        self.assertEqual(self.side_b_inputs(), (0, -127))  # Just the crouch.
        self.marth(0)  # Turning him back on mid-attempt waits for the next side-B,
        self.m.call('TestCueState', 2, 57, 7, 40, 100)  # so even a down-tilt isn't frozen.
        self.step(352)
        self.assertEqual(self.speeds, [])
        self.step(252)  # CliffCatch.
        self.assertEqual(self.speeds, [1])
        for frame in range(59):
            self.step(253)
            self.assertEqual(self.resets, [])
        self.step(253)
        self.assertEqual(self.resets, [2])

    def ledgedash_criterion(self):
        """Choose Sweetspot + Ledgedash, the menu's second row, then sweetspot."""
        menu = struct.unpack('>I', self.m.cpu.mem_read(self.base + event_exports(self.dat_path)[3], 4))[0]
        options = struct.unpack('>I', self.m.cpu.mem_read(menu + 8, 4))[0]
        self.m.cpu.mem_write(options + 44 + 6, struct.pack('>h', 1))
        self.attempt(True)
        self.step(252)  # CliffCatch unfreezes Marth but waits for the ledgedash.
        self.assertEqual(self.speeds[-1], 1)
        for frame in range(90): self.step(253)  # CliffWait.
        self.assertEqual(self.resets, [])

    def waveland(self, galint):
        self.m.cpu.mem_write(self.human + 0x1990, struct.pack('>i', galint))  # Ledge intangibility.
        self.step(29); self.step(236)  # Let go, then air dodge.
        self.m.cpu.mem_write(self.human + 0x824, struct.pack('>I', 0x18000))  # ECB_GROUND.
        for frame in range(10): self.step(43, 0)  # LandingFallSpecial is not a failed landing here.
        self.assertEqual(self.resets, [])
        self.m.call('TestCuePrevious', 0, 43)
        self.step(14, 0)  # Actionable in Wait.

    def test_ledgedash_criterion_counts_a_ledgedash_with_galint(self):
        self.ledgedash_criterion()
        self.waveland(5)
        for frame in range(59):
            self.step(14, 0)
            self.assertEqual(self.resets, [])
        self.step(14, 0)
        self.assertEqual(self.resets, [2])

    def test_ledgedash_criterion_fails_without_galint_or_on_a_ledge_option(self):
        for fail in ('galint', 'getup'):
            with self.subTest(fail=fail):
                self.tearDown(); self.setUp()
                self.ledgedash_criterion()
                if fail == 'galint': self.waveland(0)
                else: self.step(255)  # CliffClimbQuick.
                for frame in range(29):
                    self.step(14, 0)
                    self.assertEqual(self.resets, [])
                self.step(14, 0)
                self.assertEqual(self.resets, [2])


class UnderFireNativeTests(unittest.TestCase):
    def test_hit_and_death_restart_without_ending_match_at_zero_or_positive_score(self):
        from unicorn import UC_HOOK_CODE
        m = Machine()
        m.init()
        m.call('TestCueInit')
        elf = (ROOT / 'build/under-fire-native-test.elf').read_bytes()
        shoff = struct.unpack_from('>I', elf, 0x20)[0]
        shsize, shnum = struct.unpack_from('>HH', elf, 0x2E)
        sections = [struct.unpack_from('>10I', elf, shoff + i * shsize) for i in range(shnum)]
        symbols = {}
        for s in sections:
            _, kind, flags, address, offset, size, link, _, _, entsize = s
            if flags & 2 and size and kind != 8:
                m.cpu.mem_write(address, elf[offset:offset + size])
            if kind == 2:
                strings = sections[link]
                table = elf[strings[4]:strings[4] + strings[5]]
                for i in range(0, size, entsize):
                    name, value, _, _, _, section = struct.unpack_from('>IIIBBH', elf, offset + i)
                    if section: symbols[table[name:].split(b'\0', 1)[0].decode()] = value
        m.symbols['UnderFireThink'] = symbols['LedgeStallThink'] + 4  # Skip callback-pointer blrl.
        obj, data = m.call('TestCueObject', 0), m.call('TestCueData', 0)
        event, state = 0x80407200, 0x80407400
        m.cpu.mem_write(event + 0x2C, struct.pack('>I', state))
        calls = []
        bound = {symbols[name]: name for name in ('GetAllPlayerPointers', 'CheckIfFirstFrame',
                 'SaveState_Load', 'PlaceOnLedge', 'UpdateCameraBox', 'IntToFloat',
                 'Ledgestall_UpdateLavaPosition')}
        score_feed = []
        bound[0x80407C00] = 'ScoreFeed'
        bound[0x80407C04] = 'Control'
        m.cpu.mem_write(0x80300000 - 200 + 46 * 4, struct.pack('>I', 0x80407C04))
        bound[0x80364340] = 'fmod'
        m.cpu.mem_write(0x80300000 - 200 + 41 * 4, struct.pack('>I', 0x80407C00))

        def dependencies(cpu, address, size, user):
            name = bound.get(address)
            if not name: return
            if name == 'GetAllPlayerPointers':
                for n, value in ((3, obj), (4, data), (5, 0), (6, 0)): cpu.reg_write(gpr(n), value)
            elif name == 'CheckIfFirstFrame': cpu.reg_write(gpr(3), 0)
            elif name == 'IntToFloat':
                value = cpu.reg_read(gpr(3))
                if value & 0x80000000: value -= 0x100000000
                cpu.reg_write(reg.UC_PPC_REG_FPR1, struct.unpack('>Q', struct.pack('>d', float(value)))[0])
            elif name == 'ScoreFeed': score_feed.append(cpu.reg_read(gpr(3)))
            elif name == 'Control': cpu.reg_write(gpr(3), 0)
            elif name == 'fmod':
                cpu.reg_write(reg.UC_PPC_REG_FPR1, struct.unpack('>Q', struct.pack('>d', 1.0))[0])
            else:
                calls.append(name)
                if name == 'SaveState_Load':
                    self.assertEqual((cpu.reg_read(gpr(3)), cpu.reg_read(gpr(4))), (state + 0x10, 1))
                    cpu.mem_write(data + 0x10, struct.pack('>I', 253))
                    cpu.mem_write(data + 0x221F, b'\0')
                elif name == 'Ledgestall_UpdateLavaPosition':
                    self.assertEqual(struct.unpack('>f', cpu.mem_read(state + 8, 4))[0], -100)
            cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))

        hook = m.cpu.hook_add(UC_HOOK_CODE, dependencies)
        try:
            m.cpu.mem_write(state, struct.pack('>BBHIf', 1, 0, 0, 60, 10))
            m.cpu.mem_write(data + 0x10, struct.pack('>I', 253))
            m.cpu.mem_write(data + 0xB4, struct.pack('>f', 0))
            m.call('UnderFireThink', event)
            m.call('UnderFireThink', event)
            self.assertEqual(score_feed, [])
            m.cpu.mem_write(data + 0xB4, struct.pack('>f', 11))
            m.call('UnderFireThink', event)
            self.assertEqual(score_feed, [])  # Survival time no longer feeds scoring.
            self.assertEqual(bytes(m.cpu.mem_read(state + 4, 4)), struct.pack('>I',60))
            for dead in (False, True):
                for score in (0, 300):
                    for attempt in range(2):  # The think GOBJ survives and resets repeatedly.
                        calls.clear()
                        m.cpu.mem_write(state, struct.pack('>BBHIf', 1, 0, 0, score, 10))
                        m.cpu.mem_write(data + 0x10, struct.pack('>I', 14 if dead else 75))
                        m.cpu.mem_write(data + 0x221F, b'\x40' if dead else b'\0')
                        m.cpu.mem_write(data + 0x221D, b'\x08')
                        m.cpu.mem_write(0x8046B6C8, struct.pack('>IH', 8, 59))
                        for frame in range(29):
                            m.call('UnderFireThink', event)
                            self.assertEqual(calls, [])
                        self.assertEqual(bytes(m.cpu.mem_read(state + 1, 1)), b'\x01')
                        m.call('UnderFireThink', event)
                        self.assertEqual(calls, ['SaveState_Load', 'PlaceOnLedge', 'UpdateCameraBox',
                                               'Ledgestall_UpdateLavaPosition'])
                        self.assertEqual(bytes(m.cpu.mem_read(state, 8)), struct.pack('>BBHI', 0, 0, 123, 0))
                        self.assertEqual(bytes(m.cpu.mem_read(0x8046B6C8, 6)), bytes(6))
                        self.assertEqual(bytes(m.cpu.mem_read(data + 0x221D, 1)), b'\0')
        finally: m.cpu.hook_del(hook)


class ActionCueTests(unittest.TestCase):
    YELLOW, GREEN, RED = 0xFFF000DC, 0x50FF5ADC, 0xFF2828B4

    def setUp(self):
        self.m = Machine()
        self.m.init()
        self.m.call("TestCueInit")
        self.m.call("Settings_Set", 11, 4, 1)

    def show(self, tick, state, frame, end=40, rate=100, slot=0):
        m = self.m
        m.call("TestCueState", slot, state, frame, end, rate)
        m.call("TestCueTick", tick)
        m.call("TestCueDraw", slot)
        return m.call("TestCueDrawColor", slot)

    def test_normal_and_autocancel_landing_two_yellow_two_green(self):
        m = self.m
        m.call("TestCueLanding", 0, 5, 1)
        results = [self.show(i, 42, i) for i in range(8)]
        self.assertEqual(results, [0, 0, 0, self.YELLOW, self.YELLOW, self.GREEN, self.GREEN, 0])

    def test_ledge_getup_attack_and_roll_cue_at_both_percents_then_green_in_wait(self):
        for state in range(254, 260):  # Slow (100%+) and quick variants of all three.
            self.m.call("ActionCues_Clear")
            self.assertEqual(self.show(1, state, 37, 40), 0)
            self.assertEqual(self.show(2, state, 38, 40), self.YELLOW)
            self.assertEqual(self.show(3, state, 39, 40), self.YELLOW)
            self.assertEqual(self.show(4, 14, 0), self.GREEN)
            self.assertEqual(self.show(5, 14, 1), self.GREEN)
            self.assertEqual(self.show(6, 14, 2), 0)

    def test_a_ground_release_cues_its_end_then_greens_in_wait(self):
        # CaptureCut, after mashing out: no interrupt, Wait at its animation's end (DK's is 20).
        for end in (30, 20):
            self.m.call("ActionCues_Clear")
            self.assertEqual([self.show(i, 229, end - 3 + i, end) for i in range(3)], [0, self.YELLOW, self.YELLOW])
            self.assertEqual([self.show(3 + i, 14, i) for i in range(3)], [self.GREEN, self.GREEN, 0])

    def test_an_air_release_greens_at_its_30th_frame_not_its_animation_end(self):
        m = self.m
        shown = []
        for frame in range(27, 35):  # CaptureJump's animation is 50 frames.
            m.call("TestCueHeld", 0, frame)
            shown.append(self.show(frame, 230, frame, 50))
        self.assertEqual(shown, [0, self.YELLOW, self.YELLOW, self.GREEN, self.GREEN, 0, 0, 0])
        m.call("TestCueHeld", 0, 49)
        self.assertEqual(self.show(49, 230, 49, 50), 0)
        self.assertEqual(self.show(50, 29, 0), 0)  # Falling at its end is no new recovery.

    def test_missed_grabs_cue_their_end_then_green_in_wait(self):
        # Standing and running grabs (a boost grab is a running grab) have no interrupt, so
        # an IASA bit left over from a dash attack doesn't turn them green early.
        for state in (212, 214):  # Catch, CatchDash.
            self.m.call("ActionCues_Clear")
            self.m.call("TestCueIASA", 0, 1)
            self.assertEqual([self.show(i, state, 37 + i, 40) for i in range(3)], [0, self.YELLOW, self.YELLOW])
            self.m.call("TestCueIASA", 0, 0)
            self.assertEqual([self.show(3 + i, 14, i) for i in range(3)], [self.GREEN, self.GREEN, 0])
        for state in (213, 215, 216):  # CatchPull, CatchDashPull, CatchWait: the grab caught.
            self.m.call("TestCueState", 0, state, 38, 40, 100)
            self.assertEqual(self.m.call("ActionCues_Remaining", self.m.call("TestCueObject", 0)), 0xFFFFFFFF)

    def test_held_in_a_grab_isnt_cued(self):
        for state in (223, 224, 225):  # CapturePulledHi, CaptureWaitHi, CaptureDamageHi.
            self.m.call("TestCueState", 0, state, 38, 40, 100)
            self.assertEqual(self.m.call("ActionCues_Remaining", self.m.call("TestCueObject", 0)), 0xFFFFFFFF)

    def test_ledge_jump_cues_its_second_stage_and_greens_on_fall(self):
        for first, second in [(260, 261), (262, 263)]:
            self.m.call("ActionCues_Clear")
            self.assertEqual(self.show(1, first, 8, 10), 0)
            self.assertEqual(self.show(2, first, 9, 10), 0)  # The second stage is still ahead.
            self.assertEqual(self.show(3, second, 0, 12), 0)
            self.assertEqual(self.show(4, second, 10, 12), self.YELLOW)
            self.assertEqual(self.show(5, second, 11, 12), self.YELLOW)
            self.assertEqual(self.show(6, 29, 0), self.GREEN)  # Fall.
            self.assertEqual(self.show(7, 29, 1), self.GREEN)
            self.assertEqual(self.show(8, 29, 2), 0)

    def test_wavelanding_uses_actual_rate_and_end_not_normal_lag(self):
        m = self.m
        m.call("TestCueLanding", 0, 4, 0)
        results = [self.show(i, 43, i * 2, 19, 200) for i in range(10)]
        self.assertEqual(results[-3:], [0, self.YELLOW, self.YELLOW])
        self.assertEqual(self.show(10, 14, 0), self.GREEN)
        self.assertEqual(self.show(11, 14, 1), self.GREEN)
        self.assertEqual(self.show(12, 14, 2), 0)

    def test_protected_perfect_waveland_and_local_highlight_use_native_selected_slot(self):
        m = self.m
        data = m.call("TestCueData",0)
        m.cpu.mem_write(data+0x430, struct.pack(">I",9))  # Native protected colanim selects slot 0.
        m.call("TestCueProtection",0,0,2,0)
        m.call("Settings_Set",11,7,1)
        m.call("TestCueLanding",0,4,0)
        self.assertEqual(self.show(1,43,8,10),self.YELLOW)
        self.assertEqual(self.show(2,43,9,10),self.YELLOW)
        self.assertEqual(self.show(3,14,0),self.GREEN)
        self.assertEqual(self.show(4,14,1),self.GREEN)
        self.assertEqual(self.show(5,14,2),0xFF464670)
        self.assertEqual(struct.unpack(">I",m.cpu.mem_read(data+0x430,4))[0],9)
        for flag in range(8): m.call("Settings_Set",11,flag,0)
        m.call("TestCueLocal",0,0xEEBB44E6)
        m.call("TestCueDraw",0)
        self.assertEqual(m.call("TestCueDrawColor",0),0xEEBB44E6)
        self.assertEqual(m.call("TestCueDrawFlags",0),4)
        self.assertEqual(struct.unpack(">I",m.cpu.mem_read(data+0x430,4))[0],9)

    def test_all_five_landing_lags_cancelled_and_uncancelled(self):
        for state in range(70, 75):
            for rate, frames in [(100, [6, 7]), (200, [4, 6])]:
                self.m.call("ActionCues_Clear")
                self.assertEqual(self.show(1, state, frames[0], 8, rate), self.YELLOW)
                self.assertEqual(self.show(2, state, frames[1], 8, rate), self.YELLOW)
                self.assertEqual(self.show(3, 14, 0), self.GREEN)
                self.assertEqual(self.show(4, 14, 1), self.GREEN)
                self.assertEqual(self.show(5, 14, 2), 0)

    def test_aerials_and_grounded_attacks_use_iasa_before_animation_end(self):
        m = self.m
        script = 0x80403000
        m.cpu.mem_write(script, struct.pack(">II", 22 << 26, 0))
        for state in [44, 45, 46, 49, 50, 51, 55, 57, 60, 63, 64, 65, 66, 67, 68, 69]:
            m.call("ActionCues_Clear")
            m.call("TestCueIASA", 0, 0)
            m.call("TestCueScript", 0, script, 200, 1000)
            self.assertEqual(self.show(1, state, 10, 80), self.YELLOW)
            m.call("TestCueScript", 0, script, 100, 1100)
            self.assertEqual(self.show(2, state, 11, 80), self.YELLOW)
            m.call("TestCueIASA", 0, 1)
            self.assertEqual(self.show(3, state, 12, 80), self.GREEN)
            self.assertEqual(self.show(4, state, 13, 80), self.GREEN)
            self.assertEqual(self.show(5, state, 14, 80), 0)

    def test_green_completion_pulse_survives_immediate_next_action(self):
        self.assertEqual(self.show(1, 65, 38, 40), self.YELLOW)
        self.assertEqual(self.show(2, 65, 39, 40), self.YELLOW)
        self.assertEqual(self.show(3, 65, 0, 40), 0)  # Same-state rewind clears history.
        self.m.call("ActionCues_Clear")
        self.assertEqual(self.show(4, 70, 7, 8), self.YELLOW)
        self.assertEqual(self.show(5, 20, 0), self.GREEN)  # Dash on first recovered frame.
        self.assertEqual(self.show(6, 44, 0), self.GREEN)  # Next action does not shorten confirmation.
        self.assertEqual(self.show(7, 44, 1), 0)

    def test_timing_replaces_local_red_and_restores_all_native_colanim_bytes(self):
        m = self.m
        ptr = m.call("TestCueData", 0) + 0x408
        native = bytearray((i * 17 + 9) & 255 for i in range(0x180))
        native[0x80 + 0x2C:0x80 + 0x30] = self.RED.to_bytes(4, "big")
        m.cpu.mem_write(ptr, bytes(native))
        m.call("Settings_Set", 11, 3, 1)
        m.call("TestCueState", 0, 70, 6, 8, 100)
        m.call("TestCueMissed", 0, 7)
        self.assertEqual(self.show(1, 70, 6, 8), self.YELLOW)
        self.assertEqual(m.call("TestCueDrawFlags", 0), 4)
        self.assertEqual(bytes(m.cpu.mem_read(ptr, 0x180)), bytes(native))
        self.assertEqual(self.show(2, 70, 7, 8), self.YELLOW)
        self.assertEqual(self.show(3, 14, 0), self.GREEN)
        self.assertEqual(self.show(4, 14, 1), self.GREEN)
        self.assertEqual(bytes(m.cpu.mem_read(ptr, 0x180)), bytes(native))

    def test_missed_cancel_pulses_through_landing_then_stops(self):
        m = self.m
        m.call("Settings_Set", 11, 4, 0)
        m.call("Settings_Set", 11, 3, 1)
        m.call("TestCueState", 0, 70, 0, 40, 100)
        m.call("TestCueMissed", 0, 7)
        self.assertEqual([self.show(i, 70, i) for i in range(25)],
                         [0xFF282800 | m.call("TMCue_RedAlpha", i) for i in range(25)])
        self.assertEqual(self.show(25, 14, 0), 0)
        m.call("ActionCues_Clear")
        m.call("TestCueMissed", 0, 6)
        self.assertEqual(self.show(6, 70, 0), 0)

    def test_turnrun_flash_is_specific_and_independent_of_text_master(self):
        m = self.m
        m.call("Settings_Set", 11, 4, 0)
        m.call("Settings_Set", 11, 6, 1)
        m.call("Settings_Set", 11, 0, 1)
        for state in [18, 20, 21, 23]:
            m.call("ActionCues_Clear")
            self.assertEqual(self.show(1, state, 0), 0)
        m.call("ActionCues_Clear")
        self.assertEqual([self.show(i, 19, i) for i in range(25)],
                         [0xFF282800 | m.call("TMCue_RedAlpha", i) for i in range(25)])
        self.assertEqual(self.show(6, 14, 0), 0)
        self.assertEqual(self.show(7, 19, 0), self.RED)
        m.call("Settings_Set", 11, 6, 0)
        m.call("Settings_Set", 11, 3, 1)
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0)

    def test_red_pulse_holds_phase_in_pause_hitlag_and_stops_at_state_exit(self):
        m = self.m
        m.call("Settings_Set", 11, 4, 0)
        m.call("Settings_Set", 11, 3, 1)
        m.call("TestCueState", 0, 70, 0, 40, 100)
        m.call("TestCueMissed", 0, 7)
        self.assertEqual(self.show(1, 70, 0), self.RED)
        pulse = self.show(2, 70, 1)
        self.assertEqual(pulse, 0xFF28288C)
        self.assertEqual(self.show(2, 70, 1), pulse)
        m.call("TestCueFrozen", 0, 1)
        self.assertEqual(self.show(3, 70, 1), pulse)
        self.assertEqual(self.show(4, 70, 1), pulse)
        m.call("TestCueFrozen", 0, 0)
        self.assertEqual(self.show(5, 70, 2), 0xFF282864)
        self.assertEqual(self.show(6, 14, 0), 0)
        for phase in range(8):
            self.assertEqual(m.call("TMCue_RedAlpha", phase), m.call("TMCue_RedAlpha", phase + 8))

    def test_respawn_reused_gobj_keeps_renderer_and_protection(self):
        m = self.m
        self.show(1, 14, 0)
        before = m.call("TestCueDrawCount", 0)
        m.call("TestCueSpawn", 0, 2, 1)
        self.show(2, 0, 0)
        self.assertEqual(m.call("TestCueDrawCount", 0), before + 1)
        m.call("TestCueSpawn", 0, 3, 0)
        m.call("Settings_Set", 11, 7, 1)
        m.call("TestCueProtection", 0, 0, 1, 0)
        self.assertEqual(self.show(3, 13, 0), 0xFF464670)
        self.assertEqual(m.call("TestCueDrawCount", 0), before + 2)
        for flag in range(8): m.call("Settings_Set", 11, flag, 0)
        self.show(4, 14, 0)
        self.assertEqual(m.call("TestCueWrapped", 0), 0)
        m.call("TestCueSpawn", 0, 4, 1)
        self.show(5, 0, 0)
        m.call("TestCueSpawn", 0, 5, 0)
        self.show(6, 13, 0)
        self.assertEqual(m.call("TestCueDrawCount", 0), before + 5)

    def test_zelda_sheik_transforms_keep_both_renderers(self):
        # Sheik is Zelda's second fighter (ms set) and each transform swaps the
        # ms bits, so ply/ms no longer identifies the same object afterward.
        m = self.m
        m.call("Settings_Set", 11, 7, 1)  # Wraps both forms' renderers.
        for slot in [0, 1]:
            m.call("TestCueState", slot, 14, 0, 40, 100)
        for frame in range(1, 13):
            m.call("TestCueTick", frame)
            if frame % 3 == 0:
                m.call("TestCueTransform", 0)
            for slot in [0, 1]:
                before = m.call("TestCueDrawCount", slot)
                m.call("TestCueDraw", slot)
                self.assertEqual(m.call("TestCueDrawCount", slot), before + 1, (frame, slot))
        m.call("TestCueProtection", 1, 0, 1, 0)
        m.call("TestCueDraw", 1)
        self.assertEqual(m.call("TestCueDrawColor", 1), 0xFF464670)
        for flag in range(8): m.call("Settings_Set", 11, flag, 0)
        m.call("TestCueTick", 13)
        self.assertEqual([m.call("TestCueWrapped", slot) for slot in [0, 1]], [0, 0])

    def test_lcancel_entry_fallback_uses_native_integer_window(self):
        m = self.m
        m.call("Settings_Set", 11, 4, 0)
        m.call("Settings_Set", 11, 3, 1)
        m.call("TestCueInputTimer", 0, 7)
        self.assertEqual(self.show(1, 70, 0), self.RED)
        m.call("TestCueInputTimer", 0, 100)  # Entry result stays latched.
        self.assertEqual(self.show(2, 70, 1), 0xFF28288C)
        self.show(3, 14, 0)
        m.call("TestCueInputTimer", 0, 6)
        self.assertEqual(self.show(4, 70, 0), 0)

    def test_roll_windows_and_local_overlay_restore_after_draw(self):
        m = self.m
        m.call("Settings_Set", 11, 7, 1)
        for state in [181, 182, 183]:  # Spotdodge, rolls (state-independent status check).
            m.call("TestCueProtection", 0, 0, 0, 0)
            self.assertEqual(self.show(state, state, 0), 0)
            m.call("TestCueProtection", 0, 2, 0, 0)
            m.call("TestCueDraw", 0)
            self.assertEqual(m.call("TestCueDrawColor", 0), 0xFF464670)
            m.call("TestCueProtection", 0, 0, 0, 0)
            m.call("TestCueDraw", 0)
            self.assertEqual(m.call("TestCueDrawColor", 0), 0)
        for flag in range(8): m.call("Settings_Set", 11, flag, 0)
        m.call("TestCueTick", 200)
        m.call("TestCueLocal", 0, 0xAABBCCDD)
        ptr = m.call("TestCueData", 0) + 0x408
        original = bytes(m.cpu.mem_read(ptr, 0x180))
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0xAABBCCDD)
        self.assertEqual(bytes(m.cpu.mem_read(ptr, 0x180)), original)
        m.call("TestCueLocal", 0, 0)
        self.assertEqual(m.call("TestCueWrapped", 0), 0)

    def test_protection_when_all_hurt_capsules_are_protected(self):
        m = self.m
        m.call("Settings_Set", 11, 7, 1)
        m.call("TestCueCapsules", 0, 15, 1)
        self.assertEqual(self.show(1, 182, 0), 0xFF464670)
        m.call("TestCueCapsule", 0, 4, 0)
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0)  # One protected limb is not whole-body protection.
        m.call("TestCueCapsules", 0, 15, 0)
        m.call("TestCueCapsule", 0, 4, 2)
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0)
        m.call("TestCueCapsules", 0, 15, 2)
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0xFF464670)

    def test_pause_hitlag_restore_and_subfighters(self):
        m = self.m
        self.assertEqual(self.show(10, 42, 3, 5, slot=11), self.YELLOW)
        self.assertEqual(self.show(10, 42, 4, 5, slot=11), self.YELLOW)  # No extra tick on same key.
        m.call("TestCueFrozen", 11, 1)
        self.assertEqual(self.show(11, 42, 4, 5, slot=11), 0)
        m.call("TestCueFrozen", 11, 0)
        self.assertEqual(self.show(12, 42, 4, 5, slot=11), self.YELLOW)
        self.assertEqual(self.show(13, 14, 0, slot=11), self.GREEN)
        m.call("ActionCues_Clear")
        self.assertEqual(self.show(14, 14, 1, slot=11), 0)

    def test_infinite_shields_full_health_all_slots_and_off_does_not_write(self):
        m = self.m
        m.call("Settings_Set", 11, 5, 1)
        for slot in range(12):
            m.call("TestCueState", slot, 14, 0, 40, 100)
            ptr = m.call("TestCueData", slot)
            m.cpu.mem_write(ptr + 0x1998, struct.pack(">f", 8))  # SDK shield.health offset.
        m.call("TestCueTick", 1)
        for slot in range(12):
            ptr = m.call("TestCueData", slot)
            self.assertEqual(struct.unpack(">f", m.cpu.mem_read(ptr + 0x1998, 4))[0], 60)
        m.call("Settings_Set", 11, 5, 0)
        ptr = m.call("TestCueData", 0)
        m.cpu.mem_write(ptr + 0x1998, struct.pack(">f", 8))
        m.call("TestCueTick", 2)
        self.assertEqual(struct.unpack(">f", m.cpu.mem_read(ptr + 0x1998, 4))[0], 8)

    def test_version_one_migration_clears_new_flags_and_event_initialization(self):
        m = self.m
        old = bytearray(m.record())
        old[10] = 0x7F
        old[40:44] = b"\xFFABC"
        m.put(old)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 1)
        self.assertEqual(m.record()[10], 0xFF)
        self.assertEqual(m.record()[40:44], b"\x70AB\x03")
        self.assertEqual(m.read(11, 6), 0)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 0)
        m.write(16, 17, 1)
        self.assertEqual(m.record()[40:44], b"\x71AB\x03")
        self.assertEqual(m.record()[10], 0xFF)  # Version bits do not change.
        for row, flag in [(7, 3), (11, 4), (17, 6), (23, 5)]:
            self.assertEqual(m.read(16, row), m.read(11, flag))

    def test_script_lookahead_is_bounded_read_only_and_handles_native_controls(self):
        m = self.m
        script, snapshot = 0x80403000, 0x80402000
        cases = [
            ([22 << 26, 0], 100, 1),
            ([22 << 26, 0], 200, 2),
            ([(1 << 26) | 1, 22 << 26, 0], 100, 2),
            ([(2 << 26) | 12, 22 << 26, 0], 100, 2),
            ([(10 << 26), 0, 0, 0, 0, 22 << 26, 0], 100, 1),
            ([(3 << 26) | 2, (1 << 26) | 1, 4 << 26, 22 << 26, 0], 0, 2),
            ([7 << 26, script], 0, 0xFFFFFFFF),
            ([63 << 26], 0, 0xFFFFFFFF),
        ]
        for words, timer, expected in cases:
            m.cpu.mem_write(script, struct.pack(">" + "I" * len(words), *words))
            data = struct.pack(">ffII5I", timer / 100, 10, script, 0, *([0] * 5))
            m.cpu.mem_write(snapshot, data)
            self.assertEqual(m.call("TestCueScriptIASA", snapshot, 100), expected)
            self.assertEqual(bytes(m.cpu.mem_read(snapshot, len(data))), data)
        for args, expected in [((300, 100, 500), 2), ((400, 100, 500), 1), ((500, 100, 500), 0), ((300, 0, 500), 0xFFFFFFFF)]:
            self.assertEqual(m.call("TestCueRemaining", *args), expected)

    def test_character_exceptions_and_excluded_states(self):
        m = self.m
        for kind, state, common in [(24, 347, 65), (24, 350, 70), (24, 344, 49), (4, 351, 50), (4, 352, 50)]:
            self.assertEqual(m.call("ActionCues_CommonState", kind, state), common)
            m.call("ActionCues_Clear")
            m.call("TestCueKind", 0, kind)
            self.assertEqual(self.show(1, state, 38, 40), self.YELLOW)
        m.call("TestCueKind", 0, 4)
        m.call("TestCueIASA", 0, 1)
        m.call("TestCueState", 0, 352, 10, 40, 100)
        self.assertEqual(m.call("ActionCues_Remaining", m.call("TestCueObject", 0)), 3)
        m.call("TestCueKind", 0, 1)
        for state in [47, 48, 181, 183, 199, 341]:
            m.call("TestCueState", 0, state, 38, 40, 100)
            self.assertEqual(m.call("ActionCues_Remaining", m.call("TestCueObject", 0)), 0xFFFFFFFF)

    def test_new_global_editor_rows_round_trip_and_preserve_other_choices(self):
        m = self.m
        for flag in [3, 4, 5, 6]:
            m.call("Settings_Set", 11, flag, 0)
        open_editor(m, 1)
        m.write(14, 20, 6)
        for row, flag in [(7, 3), (11, 4), (17, 6), (23, 5)]:
            cursor = editor_row(row)[1]
            m.call("TestEditorInput", MENU_A, cursor)
            self.assertEqual(m.read(11, flag), 1)
            m.call("TestEditorAnimate", cursor)
            m.write(16, row, m.call("TestEditorCache", cursor))
        fresh = Machine()
        fresh.put(m.record())
        fresh.call("TestEditorInit")
        for flag in [3, 4, 6, 5]:
            self.assertEqual(fresh.call("Settings_Get", 11, flag), 1)
        self.assertEqual(fresh.read(14, 20), 6)

    def test_protection_overlay_uses_trail_palette_for_all_sources_and_lavender_for_cpu(self):
        m = self.m
        m.call("Settings_Set", 11, 7, 1)
        palette = [0xFF464670, 0x4691FF70, 0xFFE14170, 0x4BE16470, 0xA06EFF70]
        for source in [(0, 1), (0, 2), (1, 0), (2, 0)]:
            for accent, color in enumerate(palette):
                m.call("TestCuePlayer", 5, accent, accent == 4)
                m.call("TestCueState", 11, 181, 0, 40, 100)
                m.call("TestCueTick", 1)
                ptr = m.call("TestCueData", 11) + 0x408
                before = bytes(m.cpu.mem_read(ptr, 0x180))
                m.call("TestCueProtection", 11, *source, 0)
                m.call("TestCueDraw", 11)
                self.assertEqual(m.call("TestCueDrawColor", 11), color)
                self.assertEqual(bytes(m.cpu.mem_read(ptr, 0x180)), before)
                m.call("TestCueProtection", 11, 0, 0, 0)
                m.call("TestCueDraw", 11)
                self.assertEqual(m.call("TestCueDrawColor", 11), 0)
        m.call("TestCuePlayer", 5, 0, 1)  # CPU is Lavender even with a Red accent.
        m.call("TestCueProtection", 11, 0, 1, 0)
        m.call("TestCueDraw", 11)
        self.assertEqual(m.call("TestCueDrawColor", 11), palette[4])

    def test_protection_overlay_gives_each_teammate_its_own_shade(self):
        m = self.m
        m.call("Settings_Set", 11, 7, 1)
        shades = {0: [0xFF464670, 0xFF701E70, 0xFF82D270],  # Red, Orange, Pink
                  1: [0x4691FF70, 0xA06EFF70, 0x00FFFF70],  # Blue, Lavender, Cyan
                  2: [0x4BE16470, 0x8CFF2870, 0x228B2270]}  # Green, Lime, Forest

        frames = iter(range(1, 1000))

        def color(ply):
            m.call("TestCueState", ply * 2, 181, 0, 40, 100)
            m.call("TestCueTick", next(frames))  # Wraps the slot's renderer.
            m.call("TestCueProtection", ply * 2, 0, 2, 0)
            m.call("TestCueDraw", ply * 2)
            return m.call("TestCueDrawColor", ply * 2)

        for teams in [[1, 2, 1, 1], [0, 0, 1, 0], [2, 0, 2, 2], [0, 1, 1, 0]]:
            with self.subTest(teams=teams):
                for ply, team in enumerate(teams):
                    m.call("TestCuePlayer", ply, [0, 1, 3][team], int(ply == 3))  # P4 is a CPU.
                    m.call("TestCueTeam", ply, team, 1)
                m.cpu.mem_write(0x8046DB70, b"\x01")  # MatchInfo's teams flag.
                for ply, team in enumerate(teams):
                    self.assertEqual(color(ply), shades[team][teams[:ply].count(team)])
                m.cpu.mem_write(0x8046DB70, b"\x00")  # FFA: back to accents, CPU Lavender.
                for ply, team in enumerate(teams):
                    self.assertEqual(color(ply), 0xA06EFF70 if ply == 3 else
                                     [0xFF464670, 0x4691FF70, 0, 0x4BE16470][[0, 1, 3][team]])
        m.cpu.mem_write(0x8046DB70, b"\x01")
        m.call("TestCueTeam", 0, 1, 0)  # An empty port doesn't take a shade.
        m.call("TestCueTeam", 1, 0, 1)
        m.call("TestCueTeam", 2, 1, 1)
        m.call("TestCueTeam", 3, 1, 1)
        self.assertEqual(color(2), shades[1][0])
        self.assertEqual(color(3), shades[1][1])

    def test_protection_is_live_while_paused_and_timing_has_priority(self):
        m = self.m
        m.call("Settings_Set", 11, 7, 1)
        m.call("Settings_Set", 11, 0, 1)  # Text master does not disable protection.
        m.call("TestCuePlayer", 0, 1, 0)
        m.call("TestCueProtection", 0, 0, 2, 0)
        self.assertEqual(self.show(1, 42, 3, 5), self.YELLOW)
        self.assertEqual(self.show(2, 42, 4, 5), self.YELLOW)
        self.assertEqual(self.show(3, 14, 0), self.GREEN)
        self.assertEqual(self.show(4, 14, 1), self.GREEN)
        self.assertEqual(self.show(5, 14, 2), 0x4691FF70)
        m.call("Settings_Set", 11, 7, 0)
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0)
        m.call("Settings_Set", 11, 7, 1)
        m.call("ActionCues_Clear")
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0x4691FF70)
        m.call("TestCueProtection", 0, 0, 0, 0)
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0)

    def test_event_tangibility_live_toggle_overrides_without_changing_saved_settings(self):
        m = self.m
        m.write(11, 4, 0)
        m.write(11, 7, 1)
        option = 0x80407000
        m.cpu.mem_write(option, struct.pack('>h', 1))
        before_settings = m.record()
        m.call('TestCueState', 0, 14, 0, 40, 100)
        m.call('ActionCues_SetTangibilityOverlay', option)
        self.assertEqual(self.show(1, 14, 0), self.RED)
        for script, game in ((1, 0), (2, 0), (0, 1), (0, 2)):
            m.call('TestCueProtection', 0, script, game, 0)
            m.call('TestCueDraw', 0)  # No new tick: protection changes while paused.
            self.assertEqual(m.call('TestCueDrawColor', 0), 0)
        m.cpu.mem_write(option, struct.pack('>h', 0))
        m.call('TestCueDraw', 0)
        self.assertEqual(m.call('TestCueDrawColor', 0), 0xFF464670)
        m.cpu.mem_write(option, struct.pack('>h', 1))
        m.call('TestCueDraw', 0)
        self.assertEqual(m.call('TestCueDrawColor', 0), 0)
        m.call('TestCueProtection', 0, 0, 0, 0)
        m.call('TestCueDraw', 0)
        self.assertEqual(m.call('TestCueDrawColor', 0), self.RED)
        m.call('ActionCues_Clear')  # Restore clears pulse/history, retaining the event toggle.
        m.call('TestCueDraw', 0)
        self.assertEqual(m.call('TestCueDrawColor', 0), self.RED)
        self.assertEqual(m.record(), before_settings)
        m.call('ActionCues_SetTangibilityOverlay', 0)
        m.call('TestCueProtection', 0, 0, 2, 0)
        m.call('TestCueDraw', 0)
        self.assertEqual(m.call('TestCueDrawColor', 0), 0xFF464670)
        m.call('TestCueInit')  # A new scene recreates fighter objects and their native renderers.
        self.assertEqual(self.show(2, 14, 0), 0)

    def test_event_tangibility_all_fighters_priority_pulse_and_native_color_preservation(self):
        m = self.m
        option = 0x80407000
        m.cpu.mem_write(option, struct.pack('>h', 1))
        for slot in range(12):
            m.call('TestCueState', slot, 42, 3, 5, 100)
        m.call('ActionCues_SetTangibilityOverlay', option)
        for slot in range(12):
            data = m.call('TestCueData', slot)
            m.cpu.mem_write(data + 0x430, struct.pack('>I', 9))
            m.call('TestCueLocal', slot, 0xAABBCCDD)
        m.call('TestCueTick', 1)
        for slot in range(12):
            data = m.call('TestCueData', slot)
            before = bytes(m.cpu.mem_read(data, 0x23EC))
            m.call('TestCueDraw', slot)
            self.assertEqual(m.call('TestCueDrawColor', slot), self.RED)  # Wins over yellow/local.
            self.assertEqual(bytes(m.cpu.mem_read(data, 0x23EC)), before)
        m.write(11, 4, 0)
        alphas = [180, 140, 100, 60, 20, 60, 100, 140]
        for tick, alpha in enumerate(alphas[1:], 2):
            m.call('TestCueTick', tick)
            m.call('TestCueDraw', 0)
            self.assertEqual(m.call('TestCueDrawColor', 0), 0xFF282800 | alpha)
        m.call('TestCueFrozen', 0, 1)
        self.assertEqual(self.show(9, 42, 3, 5), 0xFF28288C)
        m.call('TestCueFrozen', 0, 0)
        m.call('TestCueProtection', 0, 2, 0, 0)
        m.call('TestCueTick', 10)
        m.call('TestCueProtection', 0, 0, 0, 0)
        self.assertEqual(self.show(11, 14, 0), self.RED)  # Fresh pulse when protection drops.
        m.call('TestCueCapsules', 0, 15, 2)
        m.call('TestCueLocal', 0, 0)
        m.call('TestCueDraw', 0)
        self.assertEqual(m.call('TestCueDrawColor', 0), 0)
        m.call('TestCueCapsule', 0, 4, 0)
        m.call('TestCueDraw', 0)
        self.assertEqual(m.call('TestCueDrawColor', 0), self.RED)
        m.call('TestCueSpawn', 0, 2, 1)
        m.call('TestCueDraw', 0)
        self.assertEqual(m.call('TestCueDrawColor', 0), 0)

    def test_marth_roy_counter_windows_follow_native_flags_and_overlay_toggle(self):
        m=self.m;m.init();m.call('TestCueInit');m.write(11,7,1)
        m.call('TestCuePlayer',0,1,0)
        obj=m.call('TestCueObject',0);data=m.call('TestCueData',0)
        for kind in (18,26):
            m.call('TestCueKind',0,kind)
            for state in (369,371):
                m.call('TestCueState',0,state,10,60,100)
                m.call('TestCueTick',1)
                for flags,protected in ((0,0),(0x40,0),(0x80,0),(0xC0,1)):
                    m.cpu.mem_write(data+0x221B,bytes([flags]))
                    self.assertEqual(m.call('ActionCues_IsProtected',obj),protected)
                    m.call('TestCueDraw',0)
                    self.assertEqual(m.call('TestCueDrawColor',0),0x4691FF70 if protected else 0)
                m.write(11,7,0);m.call('TestCueDraw',0)
                self.assertEqual(m.call('TestCueDrawColor',0),0)
                m.write(11,7,1)
            # Retaliation/recovery or ordinary shield do not count as a counter.
            for state in (370,372,179,341):
                m.call('TestCueState',0,state,10,60,100)
                self.assertEqual(m.call('ActionCues_IsProtected',obj),0)
        m.call('TestCueKind',0,1);m.call('TestCueState',0,369,10,60,100)
        self.assertEqual(m.call('ActionCues_IsProtected',obj),0)

    def test_counter_native_animation_callbacks_open_and_close_overlay_window(self):
        m=self.m;m.init();m.call('TestCueInit');m.write(11,7,1)
        obj=m.call('TestCueObject',0);data=m.call('TestCueData',0)
        dol=(ROOT/'build/Start.dol').read_bytes()
        for address,end in ((0x80138AA8,0x80138C20),(0x8007B1B8,0x8007B23C)):
            for section in range(18):
                offset,base,length=[struct.unpack_from('>I',dol,at+section*4)[0] for at in (0,0x48,0x90)]
                if base<=address and end<=base+length:
                    m.cpu.mem_write(address,dol[offset+address-base:offset+end-base]);break
        # Run the actual shield initializer and counter callbacks. Bound only
        # the unrelated animation-end query so it stays in the stance.
        m.cpu.mem_write(0x8006F238,bytes.fromhex('386000014e800020'))
        attrs=0x80406000;m.cpu.mem_write(attrs,bytes(0x100))
        m.cpu.mem_write(data+0x2D4,struct.pack('>I',attrs))
        m.cpu.mem_write(data+0x5E8,struct.pack('>I',0x80406400))
        m.cpu.mem_write(0x80406400,struct.pack('>I',0x80406800))
        m.symbols['NativeGroundCounter']=0x80138AA8;m.symbols['NativeAirCounter']=0x80138B64
        for kind in (18,26):
            m.call('TestCueKind',0,kind)
            for state,callback in ((369,'NativeGroundCounter'),(371,'NativeAirCounter')):
                m.call('TestCueState',0,state,1,60,100)
                m.cpu.mem_write(data+0x221B,b'\0')
                for command,expected in ((0,0),(1,1),(2,1),(0,0)):
                    m.cpu.mem_write(data+0x2204,struct.pack('>I',command))
                    m.call(callback,obj)
                    self.assertEqual(m.call('ActionCues_IsProtected',obj),expected)
                self.assertEqual(bytes(m.cpu.mem_read(data+0x221B,1)),b'\x40')

    def test_nana_belay_native_protection_on_subfighter(self):
        m = self.m
        m.write(11, 7, 1)
        m.call('TestCuePlayer', 0, 1, 0)
        m.call('TestCueKind', 0, 10)  # Popo.
        m.call('TestCueKind', 1, 11)  # Nana, using the actual subfighter slot.
        m.call('TestCueState', 0, 347, 0, 60, 100)
        obj = m.call('TestCueObject', 1)
        data = m.call('TestCueData', 1)
        # Native opcode 0x68 handler's hurt-status setter. Belay's original
        # scripts use 0x68000002 at startup and 0x68000001 during the throw.
        dol = (ROOT / 'build/Start.dol').read_bytes()
        address, end = 0x8007B62C, 0x8007B6A0
        for section in range(18):
            offset, base, length = [struct.unpack_from('>I', dol, at + section * 4)[0]
                                    for at in (0, 0x48, 0x90)]
            if base <= address and end <= base + length:
                m.cpu.mem_write(address, dol[offset + address - base:offset + end - base])
                break
        # Only bound the unrelated native color-animation request.
        m.cpu.mem_write(0x800BFFD0, bytes.fromhex('4e800020'))
        m.symbols['NativeBelayHurtStatus'] = address
        for frame, state, status in ((1, 361, 2), (2, 362, 1), (3, 364, 2),
                                     (4, 365, 1), (5, 365, 0), (6, 35, 0)):
            m.call('TestCueState', 1, state, 0, 60, 100)
            m.call('NativeBelayHurtStatus', obj, status)
            self.assertEqual(m.call('ActionCues_IsProtected', obj), int(status > 0))
            m.call('TestCueTick', frame)
            before = bytes(m.cpu.mem_read(data, 0x23EC))
            m.call('TestCueDraw', 1)
            self.assertEqual(m.call('TestCueDrawColor', 1), 0x4691FF70 if status else 0)
            self.assertEqual(bytes(m.cpu.mem_read(data, 0x23EC)), before)
            m.call('TestCueDraw', 0)
            self.assertEqual(m.call('TestCueDrawColor', 0), 0)
        m.call('NativeBelayHurtStatus', obj, 1)
        m.write(11, 7, 0)
        m.call('TestCueDraw', 1)
        self.assertEqual(m.call('TestCueDrawColor', 1), 0)

    def test_yoshi_double_jump_armor_and_move_protection(self):
        m = self.m
        m.call("Settings_Set", 11, 7, 1)
        m.call("TestCuePlayer", 0, 3, 0)
        m.call("TestCueKind", 0, 14)  # Yoshi.
        m.call("TestCueProtection", 0, 0, 0, 12000)
        self.assertEqual(self.show(1, 27, 0), 0x4BE16470)
        m.call("TestCueProtection", 0, 0, 0, 0)
        m.call("TestCueDraw", 0)
        self.assertEqual(m.call("TestCueDrawColor", 0), 0)
        m.call("TestCueKind", 0, 1)
        m.call("TestCueProtection", 0, 0, 0, 12000)  # Other armor alone is not this explicit exception.
        self.assertEqual(self.show(2, 27, 1), 0)
        m.call("TestCueProtection", 0, 2, 0, 0)
        self.assertEqual(self.show(3, 341, 4), 0x4BE16470)  # Move-granted protection has no state whitelist.

    def test_version_two_migration_preserves_turnrun_and_clears_event_initialization(self):
        m = self.m
        old = bytearray(m.record())
        old[10] = 0xBF
        old[40:44] = b"\xFFABC"
        m.put(old)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 1)
        self.assertEqual(m.record()[10], 0xFF)
        self.assertEqual(m.record()[40:44], b"\x71AB\x03")
        self.assertEqual(m.read(11, 6), 1)
        self.assertEqual(m.read(11, 7), 0)
        self.assertEqual(m.call("TMSettings_Prepare", RECORD, 1), 0)
        open_editor(m, 1)
        cursor = editor_row(25)[1]  # Protection on Global Overlays & Gameplay.
        m.call("TestEditorInput", MENU_A, cursor)
        m.call("TestEditorAnimate", cursor)
        m.write(16, 25, m.call("TestEditorCache", cursor))
        self.assertEqual(m.record()[40:44], b"\x73AB\x03")
        fresh = Machine()
        fresh.put(m.record())
        self.assertEqual(fresh.call("Settings_Get", 11, 7), 1)


class FullChargeTests(unittest.TestCase):
    """Full Charge B Moves (TM_FLAG_FULL_CHARGE) through the cue manager's
    procs: 0 (FullCharge_Early) and 3 (FullCharge_Input, before the fighters'
    input callbacks). Offsets are the game's, from doldecomp/melee."""
    FLAG = 23
    MARIO, DK, KIRBY, LINK, SHEIK, NESS, PIKACHU, SAMUS = 0, 3, 4, 6, 7, 8, 12, 13
    PUFF, MEWTWO, LUIGI, MARTH, YOUNG_LINK, PICHU, ROY = 15, 16, 17, 18, 20, 23, 26
    FIGHTER_VAR, STATE_VAR = 0x222C, 0x2340

    def setUp(self):
        self.m = Machine()
        self.m.init()
        self.m.call("TestCueInit")
        self.m.call("Settings_Set", 11, self.FLAG, 1)

    def charger(self, slot, kind, copy=0, state=14, **attrs):
        """A live fighter of this kind in this state, with special attributes
        at offsets: f<hex>=float, i<hex>=int."""
        m = self.m
        m.call("TestCueState", slot, state, 0, 40, 100)
        special = m.call("TestCueCharger", slot, kind, copy)
        for name, value in attrs.items():
            m.cpu.mem_write(special + int(name[1:], 16), struct.pack(">f" if name[0] == "f" else ">i", value))
        return m.call("TestCueData", slot)

    def put(self, slot, offset, value, fmt=">i"):
        self.m.cpu.mem_write(self.m.call("TestCueData", slot) + offset, struct.pack(fmt, value))

    def get(self, slot, offset, fmt=">i"):
        return struct.unpack(fmt, self.m.cpu.mem_read(self.m.call("TestCueData", slot) + offset, 4))[0]

    def test_stored_charges_are_full_every_frame(self):
        m = self.m
        cases = [  # (kind, copy, attributes, the count's fighter var offset, full)
            (self.SAMUS, 0, {"f18": 7.0}, 0x4, 7),
            (self.DK, 0, {"i2c": 10}, 0x0, 10),
            (self.MEWTWO, 0, {"f0": 7.0}, 0x8, 7),
            (self.SHEIK, 0, {}, 0x0, 6),
            (self.KIRBY, self.SAMUS, {"f168": 7.0}, 0xA8, 7),
            (self.KIRBY, self.DK, {"i190": 10}, 0xBC, 10),
            (self.KIRBY, self.MEWTWO, {"f384": 7.0}, 0x9C, 7),
            (self.KIRBY, self.SHEIK, {}, 0xB4, 6),
        ]
        for start in (0, 6):
            m.call("TestCueInit")
            for slot, (kind, copy, attrs, count, full) in enumerate(cases[start:start + 6]):
                self.charger(slot * 2, kind, copy, **attrs)
                self.put(slot * 2, self.FIGHTER_VAR + count, 1)
            m.call("TestCueProc", 0)
            for slot, (kind, copy, attrs, count, full) in enumerate(cases[start:start + 6]):
                self.assertEqual(self.get(slot * 2, self.FIGHTER_VAR + count), full, (kind, copy))
        # Spent (the second round's Kirby with Sheik's needles), it's full again the next frame.
        self.put(2, self.FIGHTER_VAR + 0xB4, 0)
        m.call("TestCueTick", 2)
        self.assertEqual(self.get(2, self.FIGHTER_VAR + 0xB4), 6)

    def test_kirby_gets_only_his_copys_charge(self):
        m = self.m
        self.charger(0, self.KIRBY, self.MARIO, f168=7.0, i190=10, f384=7.0)
        for offset in (0xA8, 0xBC, 0x9C, 0xB4): self.put(0, self.FIGHTER_VAR + offset, 1)
        m.call("TestCueTick", 1)
        for offset in (0xA8, 0xBC, 0x9C, 0xB4): self.assertEqual(self.get(0, self.FIGHTER_VAR + offset), 1)

    def test_held_counts_launch_at_the_first_count_past_full(self):
        m = self.m
        cases = [(self.LUIGI, 344, 0xC, 90.0), (self.LUIGI, 350, 0xC, 90.0), (self.PIKACHU, 344, 0x24, 90.0),
                 (self.PIKACHU, 349, 0x24, 90.0), (self.PICHU, 344, 0x24, 180.0), (self.PICHU, 349, 0x24, 180.0)]
        for slot, (kind, state, full, value) in enumerate(cases):
            self.charger(slot * 2, kind, state=state, **{f"f{full:x}": value})
            self.put(slot * 2, self.STATE_VAR, 3)
        # Before the animation callback, one short, so a held B adds the last one itself.
        m.call("TestCueProc", 0)
        for slot, (kind, state, full, value) in enumerate(cases):
            self.assertEqual(self.get(slot * 2, self.STATE_VAR), int(value), (kind, state))
        # Before the input callback, the count a release launches at.
        m.call("TestCueProc", 3)
        for slot, (kind, state, full, value) in enumerate(cases):
            self.assertEqual(self.get(slot * 2, self.STATE_VAR), int(value) + 1, (kind, state))
        # Not in its charging states, nor in hitlag.
        self.charger(0, self.LUIGI, state=343, fc=90.0)
        self.put(0, self.STATE_VAR, 3)
        m.call("TestCueTick", 2)
        self.assertEqual(self.get(0, self.STATE_VAR), 3)
        self.charger(0, self.LUIGI, state=344, fc=90.0)
        m.call("TestCueFrozen", 0, 1)
        m.call("TestCueProc", 0); self.put(0, self.STATE_VAR, 3); m.call("TestCueProc", 3)
        self.assertEqual(self.get(0, self.STATE_VAR), 3)

    def test_shield_breaker_and_flare_blade_release_full_from_the_animation_callback(self):
        m = self.m
        cases = [(self.MARTH, 0, 342, 0x0, 4), (self.MARTH, 0, 346, 0x0, 4), (self.ROY, 0, 342, 0x0, 7),
                 (self.ROY, 0, 346, 0x0, 7), (self.KIRBY, self.MARTH, 493, 0x35C, 4), (self.KIRBY, self.ROY, 535, 0x370, 7)]
        for slot, (kind, copy, state, full, value) in enumerate(cases):
            self.charger(slot * 2, kind, copy, state=state, **{f"i{full:x}": value})
        m.call("TestCueProc", 0)
        for slot in range(6): self.assertEqual(m.call("TestCueAnimCalls", slot * 2), 0)
        m.call("TestCueProc", 3)
        for slot, (kind, copy, state, full, value) in enumerate(cases):
            self.assertEqual((m.call("TestCueAnimCalls", slot * 2), m.call("TestCueAnimCount", slot * 2)),
                             (1, value * 30), (kind, copy, state))
        # Not in hitlag, when the game runs no callbacks, nor when it's off.
        m.call("TestCueFrozen", 0, 1)
        m.call("TestCueProc", 3)
        self.assertEqual(m.call("TestCueAnimCalls", 0), 1)
        m.call("TestCueFrozen", 0, 0)
        m.call("Settings_Set", 11, self.FLAG, 0)
        m.call("TestCueProc", 3)
        self.assertEqual(m.call("TestCueAnimCalls", 0), 1)

    def test_rollout_and_bows_are_held_at_their_max(self):
        m = self.m
        cases = [  # (kind, copy, state, count offset, full offset, full, float count)
            (self.PUFF, 0, 348, 0x2C, 0xA4, 180.0, False), (self.PUFF, 0, 356, 0x2C, 0xA4, 180.0, False),
            (self.KIRBY, self.PUFF, 477, 0x2C, 0x324, 180.0, False),
            (self.LINK, 0, 344, 0x4, 0x0, 60.0, True), (self.YOUNG_LINK, 0, 349, 0x4, 0x0, 45.0, True),
            (self.KIRBY, self.LINK, 403, 0x4, 0x268, 60.0, True),
        ]
        for slot, (kind, copy, state, count, full, value, is_float) in enumerate(cases):
            self.charger(slot * 2, kind, copy, state=state, **{f"f{full:x}": value})
            self.put(slot * 2, self.STATE_VAR + count, 0)
        m.call("TestCueTick", 1)
        for slot, (kind, copy, state, count, full, value, is_float) in enumerate(cases):
            got = self.get(slot * 2, self.STATE_VAR + count, ">f" if is_float else ">i")
            self.assertEqual(got, value if is_float else int(value), (kind, copy, state))
        # Kirby's Young Link bow, and a Link past his bow's states.
        self.charger(0, self.KIRBY, self.YOUNG_LINK, state=519, f27c=45.0)
        self.charger(2, self.LINK, state=350, f0=60.0)
        self.put(0, self.STATE_VAR + 4, 0, ">f"); self.put(2, self.STATE_VAR + 4, 0, ">f")
        m.call("TestCueTick", 2)
        self.assertEqual(self.get(0, self.STATE_VAR + 4, ">f"), 45.0)
        self.assertEqual(self.get(2, self.STATE_VAR + 4, ">f"), 0.0)

    def test_pk_flash_and_dins_fire_explode_full_size(self):
        m = self.m
        charges = [m.call("TestChargeItem", 0, 68, 150), m.call("TestChargeItem", 1, 145, 150),
                   m.call("TestChargeItem", 2, 108, 125), m.call("TestChargeItem", 3, 69, 150)]
        for charge in charges: m.cpu.mem_write(charge, struct.pack(">f", 0.5))
        m.call("TestCueTick", 1)
        got = [struct.unpack(">f", m.cpu.mem_read(charge, 4))[0] for charge in charges]
        self.assertEqual(got, [1.5, 1.5, 1.25, 0.5])  # Not another item.

    def test_off_and_dead_or_sleeping_fighters_are_left_alone(self):
        m = self.m
        self.charger(0, self.SAMUS, f18=7.0)
        self.charger(2, self.LUIGI, state=344, fc=90.0)
        self.charger(4, self.MARTH, state=342, i0=4)
        self.charger(6, self.DK, i2c=10)
        charge = m.call("TestChargeItem", 0, 68, 150)
        m.cpu.mem_write(charge, struct.pack(">f", 0.5))
        self.put(0, self.FIGHTER_VAR + 4, 2); self.put(2, self.STATE_VAR, 5); self.put(6, self.FIGHTER_VAR, 1)
        m.call("TestCueSpawn", 6, 0, 1)  # Dead.
        m.call("Settings_Set", 11, self.FLAG, 0)
        m.call("TestCueTick", 1)
        self.assertEqual((self.get(0, self.FIGHTER_VAR + 4), self.get(2, self.STATE_VAR), m.call("TestCueAnimCalls", 4)),
                         (2, 5, 0))
        self.assertEqual(struct.unpack(">f", m.cpu.mem_read(charge, 4))[0], 0.5)
        m.call("Settings_Set", 11, self.FLAG, 1)
        m.call("TestCueTick", 2)
        self.assertEqual((self.get(0, self.FIGHTER_VAR + 4), self.get(2, self.STATE_VAR), m.call("TestCueAnimCalls", 4)),
                         (7, 91, 1))
        self.assertEqual(self.get(6, self.FIGHTER_VAR), 1)  # The dead DK's isn't touched.


class InvincibilityStoplightTests(unittest.TestCase):
    """The last eight protected frames: four red, then four yellow."""
    RED, YELLOW = 0xFF282896, 0xFFF00096
    BLUE, LAVENDER = 0x4691FF70, 0xA06EFF70  # Invincibility Overlay: P1's Blue accent, a CPU.
    STOPLIGHT = 12  # TM_FLAG_INVINCIBILITY_ENDING.
    SCRIPT = 0x80403000
    MORE = 9  # Nine or more protected frames left.

    def setUp(self):
        m = self.m = Machine()
        m.init(); m.call("TestCueInit")
        m.call("Settings_Set", 11, self.STOPLIGHT, 1)
        m.call("TestCuePlayer", 0, 1, 0)
        m.call("TestCueState", 0, 181, 0, 40, 100)
        self.frame = 1
        m.call("TestCueTick", self.frame)  # Wraps the slot's renderer.

    def draw(self, slot=0):
        self.m.call("TestCueDraw", slot)
        return self.m.call("TestCueDrawColor", slot)

    def tick(self, slot=0):
        self.frame += 1
        self.m.call("TestCueTick", self.frame)
        return self.draw(slot)

    def left(self, slot=0):
        return signed(self.m.call("TestCueProtectionLeft", slot))

    def ledge(self, frames, respawn=0, held=0, star=-1, kind=None):
        """The engine's timers after this frame's update, counted down from the
        frame before: two simulated frames. Read the result with draw()."""
        if kind is None: kind = 2 if frames else 1 if respawn else 0
        m = self.m
        m.call("TestCueProtection", 0, 0, kind, 0)
        before = [value + 1 if value > 0 else value for value in (frames, respawn, star)]
        m.call("TestCueEngine", 0, before[0], before[1], held, before[2])
        self.frame += 1; m.call("TestCueTick", self.frame)
        m.call("TestCueEngine", 0, frames, respawn, held, star)
        self.frame += 1; m.call("TestCueTick", self.frame)

    def script(self, words, timer, frame=10, offset=0):
        """Point the script at words[offset] with timer frames to its next command."""
        self.m.cpu.mem_write(self.SCRIPT, struct.pack(">" + "I" * len(words), *words))
        self.m.call("TestCueScript", 0, self.SCRIPT + offset * 4, timer * 100, frame * 100)

    def test_ledge_timer_shows_four_red_then_four_yellow_before_vulnerability(self):
        colors = []
        for frames in range(12, -1, -1):
            self.ledge(frames)
            self.assertEqual(self.left(), min(frames, self.MORE))
            colors.append(self.draw())
        self.assertEqual(colors, [0] * 4 + [self.RED] * 4 + [self.YELLOW] * 4 + [0])

    def test_a_timer_event_code_holds_never_counts_down(self):
        """Techchase re-arms a 1-frame ledge timer every frame it protects the CPU."""
        m = self.m
        m.call("Settings_Set", 11, 7, 1)
        for _ in range(4):
            m.call("TestCueProtection", 0, 0, 1, 0)
            m.call("TestCueEngine", 0, 1, 0, 0, -1)
            self.assertEqual((self.tick(), self.left()), (self.BLUE, self.MORE))
        m.call("TestCueProtection", 0, 0, 0, 0)
        m.call("TestCueEngine", 0, 0, 0, 0, -1)
        self.assertEqual(self.tick(), 0)
        # A new timer counts once the engine has taken a frame off it.
        m.call("TestCueProtection", 0, 0, 2, 0)
        m.call("TestCueEngine", 0, 3, 0, 0, -1)
        self.assertEqual((self.tick(), self.left()), (self.BLUE, self.MORE))
        m.call("TestCueEngine", 0, 2, 0, 0, -1)
        self.assertEqual((self.tick(), self.left()), (self.YELLOW, 2))
        m.call("TestCueTick", self.frame)  # Paused: the same frame again keeps the count.
        self.assertEqual(self.draw(), self.YELLOW)
        m.call("ActionCues_Clear")  # A restore forgets it.
        self.assertEqual((self.draw(), self.left()), (self.BLUE, self.MORE))
        # Starman's timer too.
        m.call("TestCueProtection", 0, 0, 0, 0)
        for _ in range(3):
            m.call("TestCueEngine", 0, 0, 0, 0, 2)
            self.assertEqual((self.tick(), self.left()), (self.BLUE, self.MORE))

    def test_overlay_colors_hold_until_the_stoplight_which_is_the_same_for_everyone(self):
        m = self.m
        m.call("Settings_Set", 11, 7, 1)
        expected = lambda base: [base] * 2 + [self.RED] * 4 + [self.YELLOW] * 4 + [0]
        for accent, cpu, base in ((1, 0, self.BLUE), (0, 1, self.LAVENDER)):
            m.call("TestCuePlayer", 0, accent, cpu)
            colors = []
            for frames in range(10, -1, -1):
                self.ledge(frames); colors.append(self.draw())
            self.assertEqual(colors, expected(base))
        # An event's CPU palette, Off included, and the dropped-invincibility pulse leave it alone.
        option = 0x80407000
        m.cpu.mem_write(option, struct.pack(">hh", 0, 1))
        m.call("ActionCues_SetCPUInvincibilityOverlay", option)
        self.ledge(5); self.assertEqual(self.draw(), self.RED)
        m.call("ActionCues_SetTangibilityOverlay", option + 2)
        self.ledge(9); self.assertEqual(self.draw(), 0)
        self.ledge(1); self.assertEqual(self.draw(), self.YELLOW)
        self.ledge(0); self.assertEqual(self.draw() & 0xFFFFFF00, 0xFF282800)  # Then the vulnerable pulse.

    def test_respawn_and_ledge_timers_combine_as_the_native_countdown_does(self):
        for (ledge, respawn, held, kind), left in (
            ((3, 1, 0, 2), 3), ((1, 3, 0, 2), 3), ((2, 6, 0, 2), 6), ((2, 12, 0, 2), self.MORE),
            ((0, 2, 0, 1), 2),
            ((2, 0, 1, 2), self.MORE),  # The 0x2221 hold: no timer ends it.
            ((0, 0, 0, 1), self.MORE),  # Set with no timer (Escape Samus's invincibility).
        ):
            with self.subTest(ledge=ledge, respawn=respawn, held=held):
                self.ledge(ledge, respawn, held, kind=kind)
                self.assertEqual(self.left(), left)

    def test_starman_counts_down_its_own_timer(self):
        for star, left, color in ((6, 6, self.RED), (1, 1, self.YELLOW), (9, self.MORE, 0), (0, self.MORE, 0)):
            self.ledge(0, star=star)
            self.assertEqual(self.left(), left)
            self.assertEqual(self.draw(), color)
        self.ledge(0)
        self.assertEqual((self.left(), self.draw()), (0, 0))

    def test_script_intangibility_ends_on_its_body_state_command(self):
        m = self.m
        # A roll: intangible on frame 4 (0x68 state 2), vulnerable on frame 20 (0x68 state 0).
        roll = [(2 << 26) | 4, (26 << 26) | 2, (2 << 26) | 20, 26 << 26, 0]
        m.call("TestCueProtection", 0, 2, 0, 0)
        colors = []
        for frame in range(10, 21):
            if frame == 20: m.call("TestCueProtection", 0, 0, 0, 0)
            self.script(roll, 20 - frame, frame, offset=3)
            self.assertEqual(self.left(), min(20 - frame, self.MORE))
            colors.append(self.tick())
        self.assertEqual(colors, [0] * 2 + [self.RED] * 4 + [self.YELLOW] * 4 + [0])
        # A synchronous timer still to run, and a script that ends while protected.
        m.call("TestCueProtection", 0, 2, 0, 0)
        self.script([(2 << 26) | 14, 26 << 26, 0], 0)
        self.assertEqual(self.left(), 4)
        self.script([(26 << 26) | 1, 0], 1)
        self.assertEqual(self.left(), self.MORE)

    def test_whole_body_hurtbox_commands_count_too(self):
        m = self.m
        m.call("TestCueCapsules", 0, 15, 2)
        for bone in range(15): m.call("TestCueBone", 0, bone, bone)
        for words, timer, left in (
            ([27 << 26, 0], 2, 2),  # 0x6C: every hurtbox normal.
            ([(28 << 26) | (4 << 18), 0], 3, 3),  # 0x70: bone 4 normal, so not the whole body.
            ([(28 << 26) | (99 << 18), 0], 1, self.MORE),  # No hurtbox on bone 99.
            ([(27 << 26) | 1, 0], 1, self.MORE),  # Every hurtbox still protected.
        ):
            with self.subTest(words=words):
                self.script(words, timer)
                self.assertEqual(self.left(), left)

    def test_hitlag_holds_the_script_but_not_the_timers(self):
        m = self.m
        m.call("TestCueProtection", 0, 2, 0, 0)
        self.script([26 << 26, 0], 2)
        m.call("TestCueFrozen", 0, 1)
        self.assertEqual(self.left(), self.MORE)
        self.assertEqual(self.tick(), 0)
        m.call("TestCueProtection", 0, 0, 0, 0)
        self.ledge(2)
        self.assertEqual(self.left(), 2)
        self.assertEqual(self.draw(), self.YELLOW)

    def test_unknown_ends_show_nothing(self):
        m = self.m
        m.call("TestCueProtection", 0, 2, 0, 0)
        m.call("TestCueScript", 0, 0x1000, 0, 1000)  # Unreadable.
        self.assertEqual(self.left(), -1)
        self.assertEqual(self.tick(), 0)
        self.ledge(10, kind=2)
        m.cpu.mem_write(m.call("TestCueData", 0) + 0x1988, struct.pack(">i", 2))
        self.assertEqual(self.left(), self.MORE)  # The ledge outlasts the lookahead.
        self.ledge(3, kind=2)
        m.cpu.mem_write(m.call("TestCueData", 0) + 0x1988, struct.pack(">i", 2))
        self.assertEqual(self.left(), -1)
        # Counters and Yoshi's armor have no countdown to read, even over a timer.
        data = m.call("TestCueData", 0)
        self.ledge(2)
        m.call("TestCueKind", 0, 18); m.call("TestCueState", 0, 369, 10, 60, 100)
        m.cpu.mem_write(data + 0x221B, b"\xC0")
        self.assertEqual((self.left(), self.draw()), (self.MORE, 0))
        m.cpu.mem_write(data + 0x221B, b"\x00")
        m.call("TestCueKind", 0, 14); m.call("TestCueState", 0, 27, 0, 40, 100)
        m.call("TestCueProtection", 0, 0, 2, 12000)
        self.assertEqual((self.left(), self.draw()), (self.MORE, 0))

    def test_actionable_cue_keeps_priority_and_toggles_apply_while_paused(self):
        m = self.m
        data = m.call("TestCueData", 0)
        m.cpu.mem_write(data + 0x408, bytes((i * 7 + 3) & 255 for i in range(384)))
        before = bytes(m.cpu.mem_read(data + 0x408, 384))
        self.ledge(2)
        self.assertEqual(self.draw(), self.YELLOW)
        self.assertEqual(bytes(m.cpu.mem_read(data + 0x408, 384)), before)
        m.cpu.mem_write(data + 0x408, bytes(384))  # No native tint, so a plain draw reads 0.
        m.call("Settings_Set", 11, self.STOPLIGHT, 0)
        self.assertEqual(self.draw(), 0)
        m.call("Settings_Set", 11, self.STOPLIGHT, 1)
        self.assertEqual(self.draw(), self.YELLOW)
        m.call("Settings_Set", 11, 4, 1)  # Actionable Yellow>Green.
        m.call("TestCueLanding", 0, 5, 1)
        m.call("TestCueState", 0, 42, 3, 40, 100)
        self.ledge(2)
        self.assertEqual((self.left(), self.draw()), (2, 0xFFF000DC))


class LedgedashLogicTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine()
        self.attempt = 0x80402000
        self.sample = 0x80403000
        self.m.call("LdshAttempt_Reset", self.attempt)

    def step(self, criterion, **changes):
        fields = ["on_ledge", "released", "airdodge", "grounded", "actionable", "galint", "attack_dash", "egg_pop", "dead", "ledge_option", "frozen", "target_ready"]
        values = dict.fromkeys(fields, 0)
        values["target_ready"] = 1
        values.update(changes)
        self.m.cpu.mem_write(self.sample, struct.pack(">12i", *(values[x] for x in fields)))
        return self.m.call("LdshAttempt_Step", self.attempt, self.sample, criterion)

    def begin(self, criterion):
        self.assertEqual(self.step(criterion, on_ledge=1), 0)
        self.assertEqual(self.step(criterion, released=1), 0)

    def test_approach_inputs_do_not_fail_or_start_attempt_timer(self):
        for _ in range(250):
            self.assertEqual(self.step(0, airdodge=1), 0)
        self.assertEqual(struct.unpack(">2i", self.m.cpu.mem_read(self.attempt, 8)), (0, 0))
        self.begin(0)
        self.assertEqual(self.step(0, grounded=1, actionable=1, galint=5), 1)

    def test_galint_and_waveland_are_distinct(self):
        self.begin(0)
        self.assertEqual(self.step(0, airdodge=1, grounded=1, galint=8), 0)
        self.assertEqual(self.step(0, grounded=1, actionable=1, galint=3), 1)
        self.assertEqual(self.step(0, dead=1), 1)  # Resolved once, even if later conditions change.
        self.m.call("LdshAttempt_Reset", self.attempt)
        self.begin(1)
        self.assertEqual(self.step(1, airdodge=1, grounded=1, galint=0), 1)
        self.m.call("LdshAttempt_Reset", self.attempt)
        self.begin(1)
        self.assertEqual(self.step(1, grounded=1, actionable=1, galint=9), 2)  # NIL is not a waveland.

    def test_protected_action_waits_and_fails_when_window_expires(self):
        self.begin(2)
        self.assertEqual(self.step(2, airdodge=1, grounded=1), 0)
        self.assertEqual(self.step(2, grounded=1, actionable=1, galint=4), 0)
        self.assertEqual(self.step(2, grounded=1, galint=3, attack_dash=1), 1)
        self.m.call("LdshAttempt_Reset", self.attempt)
        self.begin(2)
        self.assertEqual(self.step(2, grounded=1, actionable=1, galint=2), 0)
        self.assertEqual(self.step(2, grounded=1, galint=0, attack_dash=1), 2)

    def test_minimum_galint_is_inclusive_and_uses_first_actionable_frame(self):
        for criterion, minimum in ((0, 1), (4, 4), (5, 7), (6, 10)):
            for galint in (0, minimum - 1, minimum, minimum + 1, 30):
                with self.subTest(criterion=criterion, galint=galint):
                    self.m.call("LdshAttempt_Reset", self.attempt)
                    self.begin(criterion)
                    self.assertEqual(self.step(criterion, airdodge=1, grounded=1, galint=30), 0)
                    result = 1 if galint >= minimum else 2
                    self.assertEqual(self.step(criterion, grounded=1, actionable=1, galint=galint), result)
                    self.assertEqual(self.step(criterion, galint=99), result)

    def test_minimum_galint_survives_immediate_jump_on_actionable_frame(self):
        self.begin(6)
        self.assertEqual(self.step(6, airdodge=1, grounded=1, galint=20), 0)
        self.assertEqual(self.step(6, grounded=0, actionable=1, galint=10), 1)

    def test_egg_pop_uses_collision_eligibility_and_unavailable_setup_is_excluded(self):
        self.begin(3)
        self.assertEqual(self.step(3, airdodge=1, grounded=1), 0)
        self.assertEqual(self.step(3, grounded=1, actionable=1, galint=4), 0)
        self.assertEqual(self.step(3, grounded=1, galint=3), 0)  # Damage without a pop is not success.
        self.assertEqual(self.step(3, egg_pop=1, galint=0, frozen=1), 1)  # Verified last-frame collision.
        self.m.call("LdshAttempt_Reset", self.attempt)
        self.assertEqual(self.step(3, on_ledge=1, target_ready=0), 0)
        self.assertEqual(self.step(3, released=1, target_ready=0), 3)

    def test_attempt_timeout_death_and_hitlag(self):
        self.begin(0)
        before = bytes(self.m.cpu.mem_read(self.attempt, 32))
        for _ in range(300): self.assertEqual(self.step(0, frozen=1), 0)
        self.assertEqual(bytes(self.m.cpu.mem_read(self.attempt, 32)), before)
        self.assertEqual(self.step(0, dead=1), 2)
        self.m.call("LdshAttempt_Reset", self.attempt)
        self.begin(0)
        for _ in range(179): self.assertEqual(self.step(0), 0)
        self.assertEqual(self.step(0), 2)

    def test_surface_selection_ground_platform_and_final_destination(self):
        surface, result = 0x80401000, 0x80401100
        def choose(values, platform, desired=20):
            self.m.cpu.mem_write(surface, struct.pack(">4f2i", *values))
            ok = self.m.call("TestLdshSurface", surface, desired * 100, 0, platform, result)
            return ok, struct.unpack(">2f", self.m.cpu.mem_read(result, 8))
        fd = (-85, 0, 85, 0, 0, 1)
        self.assertEqual(choose(fd, 1)[0], 0)  # Platform request cannot invent an airborne target.
        self.assertEqual(choose(fd, 0), (1, (20.0, 0.0)))  # Explicit Ground fallback.
        platform = (-30, 25, 30, 25, 1, 1)
        self.assertEqual(choose(platform, 1), (1, (20.0, 25.0)))
        self.assertEqual(choose(platform, 0)[0], 0)
        self.assertEqual(choose(platform, 1, 60), (1, (27.0, 25.0)))
        self.assertEqual(choose((-2, 0, 2, 0, 0, 1), 0)[0], 0)
        self.assertEqual(choose((-85, 0, 85, 0, 0, 0), 0)[0], 0)

    def test_attack_dash_classifier_keeps_grabs_and_adds_initial_dash(self):
        m = self.m
        self.assertEqual(m.call("Ldsh_IsAttackDash", 1, 20), 1)
        self.assertEqual(m.call("Ldsh_IsAttackDash", 1, 21), 0)  # Sustained run is distinct.
        self.assertEqual(m.call("Ldsh_IsAttackDash", 1, 14), 0)
        self.assertEqual(m.call("Ldsh_IsAttackDash", 2, 44), 1)

    def test_original_reset_checks_and_harder_criterion_opportunity(self):
        m=self.m
        # Original falling-start airdodge, actual failures and grounded cutoff.
        self.assertEqual(m.call("Ldsh_LegacyResetFailure",236,8,0,0,0,0),0)
        self.assertEqual(m.call("Ldsh_LegacyResetFailure",236,9,0,0,0,0),1)
        self.assertEqual(m.call("Ldsh_LegacyResetFailure",14,12,0,1,1,0),1)
        self.assertEqual(m.call("Ldsh_LegacyResetFailure",14,12,0,1,1,1),0)
        for state in [42,43,13]:
            self.assertEqual(m.call("Ldsh_LegacyResetFailure",state,20,0,1,1,0),0)
        self.assertEqual(m.call("Ldsh_LegacyResetFailure",0,0,1,0,0,1),1)

    def test_first_recovered_jump_still_counts_default_galint(self):
        self.begin(0)
        self.assertEqual(self.step(0, airdodge=1, grounded=1, galint=8),0)
        self.assertEqual(self.step(0, grounded=0, actionable=1, galint=4),1)

    def test_random_egg_distance_inclusive_bounds_and_reversed_limits(self):
        m=self.m
        for low,high in [(10,35),(35,10),(20,20)]:
            distances=[m.call("Ldsh_RandomDistance",low,high,roll) for roll in range(abs(high-low)+1)]
            self.assertEqual(distances,list(range(min(low,high),max(low,high)+1)))

    def test_egg_random_choices_change_only_on_reset_and_survive_restore_recreate(self):
        m=self.m; placement,options=0x80402000,0x80402100
        m.cpu.mem_write(placement,bytes(8))
        m.cpu.mem_write(options,struct.pack(">5i",2,20,1,10,35))
        m.call("LdshEgg_Choose",placement,options,1,1,7)
        saved=bytes(m.cpu.mem_read(placement,8))
        self.assertEqual(struct.unpack(">2i",saved),(1,17))
        for contact in range(50):
            m.call("LdshEgg_Choose",placement,options,0,contact%2,contact)
            self.assertEqual(bytes(m.cpu.mem_read(placement,8)),saved)
        m.call("LdshEgg_Choose",placement,options,1,0,20)
        self.assertEqual(struct.unpack(">2i",m.cpu.mem_read(placement,8)),(0,30))
        m.cpu.mem_write(placement,saved)  # Event-data restore carries the previous choice.
        m.call("LdshEgg_Choose",placement,options,0,0,20)
        self.assertEqual(bytes(m.cpu.mem_read(placement,8)),saved)
        m.cpu.mem_write(options,struct.pack(">5i",0,25,0,10,35))
        m.call("LdshEgg_Choose",placement,options,1,1,7)
        self.assertEqual(struct.unpack(">2i",m.cpu.mem_read(placement,8)),(0,25))


if __name__ == "__main__":
    unittest.main()
