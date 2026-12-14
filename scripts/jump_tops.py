"""Print how high the top of each character gets in a short hop, a full hop and a double jump.

src/jump_lines.h's JumpTops table comes from this, and tests/test_grabercise.py checks it
against it. Fox and Falco's lines are their lasers instead (src/laser_jumps.h), but their
rows are measured the same way.

The top of the character is the top of its highest hurtbox: ftData + 0x30 holds the count
and the hurtboxes (bone, height, grabbable, two offsets and a radius, 0x28 bytes each), and
the game puts each end at its bone's world matrix times the offset (lb_8000B1CC) and measures
the radius in that matrix's space (lbColl_80006E58), so the top of a capsule is its higher
end plus the radius times the length of the matrix's y row. The skeleton is posed as
scripts/laser_heights.py poses it, frame by frame of the move's animation.

Each jump is walked from the ISO's attributes, as the game moves it, and the line is the
highest the top reaches, above where the jump started:

- A hop off the ground (JumpF): its first frame rises the whole speed (ftCo_Jump_Phys skips
  gravity once), then gravity before each move, falling no faster than the terminal speed.
  The state starts in KneeBend's animation proc at frame 0, so airborne frame k shows the
  animation's frame k - 1; past its end the fighter is in Fall.
- A double jump (JumpAerialF): the full hop's speed times air_jump_v_multiplier, gravity
  before each move from its first frame (ftCo_JumpAerial_Enter_Basic, ft_80084DB0), above
  where the fighter was the frame before it. Past its end the fighter is in FallAerial.
- Ness's, Peach's, Yoshi's and Mewtwo's double jumps start with no speed and rise with their
  animation instead (ftNs/ftPe/ftYs/ftMt_JumpAerial_Enter set the physics to ft_800851D0:
  each frame's vertical speed is TransN's change, times the model scale). Their action's
  first animation flag (x594_b0, the action table's flags 0x80000000) takes TransN out of
  the pose (ftAnim_8006E054 zeroes its translation), and Fighter_ChangeMotionState zeroes
  the first frame's change, so frame k is TransN's height at frame k - 1 less frame 0's.
- Kirby and Jigglypuff jump up to five times in the air, each from its own speed in their
  special attributes (x14, the first jump's first: ftCo_800D74A4) with gravity first
  (ft_80084E1C), in JumpAerialF1 to F5. Their double jump rows are the first.

Usage: python -I scripts/jump_tops.py [path/to/melee.iso]   (from the repository root)
"""
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fighter_move_data as f  # noqa: E402
import fighter_ecb_pose as pose  # noqa: E402


# Every character a player can pick, by internal kind (MexTK's FTKIND_*): Nana is Popo's
# partner and never the player, so her row is Popo's.
CAST = ['PlMr', 'PlFx', 'PlCa', 'PlDk', 'PlKb', 'PlKp', 'PlLk', 'PlSk', 'PlNs', 'PlPe', 'PlPp', None,
        'PlPk', 'PlSs', 'PlYs', 'PlPr', 'PlMt', 'PlLg', 'PlMs', 'PlZd', 'PlCl', 'PlDr', 'PlFc', 'PlPc',
        'PlGw', 'PlGn', 'PlFe']
NAMES = ['Mario', 'Fox', 'Captain Falcon', 'Donkey Kong', 'Kirby', 'Bowser', 'Link', 'Sheik', 'Ness',
         'Peach', 'Popo', 'Nana', 'Pikachu', 'Samus', 'Yoshi', 'Jigglypuff', 'Mewtwo', 'Luigi', 'Marth',
         'Zelda', 'Young Link', 'Dr. Mario', 'Falco', 'Pichu', 'Mr. Game & Watch', 'Ganondorf', 'Roy']
POPO, NANA = 10, 11
KIRBY, JIGGLYPUFF = 4, 15
MULTI_JUMPS = 5
ROOT_MOTION = 0x80000000  # The action's x594_b0.
LAND_FRAMES = 200
FALLEN = 40.  # Taller than anyone: a jump this far under its peak has no higher top to come.
JOBJ_INSTANCE = 0x1000
TRANSN = 1  # The common part (FtPart_TransN).


def game_joints(body, at, parent, out, flags):
    """The skeleton's joints in the game's order (ftParts_SetupParts, and a FigaTree's
    nodes): depth first, children before the next, but not into an instance's children.
    Each is (parent, rotation, scale, translation), with its HSD_Joint flags apart."""
    while at:
        child, nxt, flag = f.u32(body, at + 8), f.u32(body, at + 0xC), f.u32(body, at + 4)
        r, s, t = (struct.unpack_from('>3f', body, at + o) for o in (0x14, 0x20, 0x2C))
        index = len(out)
        out.append((parent, r, s, t))
        flags.append(flag)
        if child and not flag & JOBJ_INSTANCE:
            game_joints(body, child, index, out, flags)
        at = nxt


def reserved_parts(co, kind):
    """The kind's parts left empty for joints added later (ftParts_8007506C): PlCo's
    ftLoadCommonData + 0x14 points to one list per kind, its entries 4 bytes each, the
    part first."""
    body, roots = co
    lists = f.u32(body, roots['ftLoadCommonData'] + 0x14)
    entry = f.u32(body, lists + kind * 4)
    if not entry:
        return set()
    at, count = f.u32(body, entry), f.u32(body, entry + 4)
    return {body[at + 4 * i] for i in range(count)}


class Fighter:
    def __init__(self, iso, prefix, kind, co):
        pl, self.aj = f.read_file(iso, prefix + '.dat'), f.read_file(iso, prefix + 'AJ.dat')
        model = f.read_file(iso, prefix + 'Nr.dat')
        self.body, roots = f.archive(pl)
        ft = self.ftdata = next(off for n, off in roots.items() if n.startswith('ftData'))
        common, ext = f.u32(self.body, ft), f.u32(self.body, ft + 4)
        self.scale = f.f32(self.body, common + 0x8C)
        self.attr = {name: f.f32(self.body, common + off) for off, name in (
            (0x40, 'jump_v'), (0x4C, 'hop_v'), (0x50, 'air_jump_mult'), (0x5C, 'gravity'), (0x60, 'terminal'))}
        self.multi = [f.f32(self.body, ext + 0x14 + 4 * i) for i in range(MULTI_JUMPS)]
        hurt = f.u32(self.body, ft + 0x30)
        self.hurtboxes = [struct.unpack_from('>3i7f', self.body, f.u32(self.body, hurt + 4) + i * 0x28)
                          for i in range(f.u32(self.body, hurt))]
        self.actions, self.scripts = {}, {}
        table = f.u32(self.body, ft + 0x0C)
        for i in range(700):
            at = table + i * 0x18
            if at + 0x18 > len(self.body):
                break
            name = f.u32(self.body, at)
            if name and name < len(self.body):
                short = self.body[name:].split(b'\0', 1)[0].decode('ascii', 'replace')
                short = short.split('ACTION_')[-1].replace('_figatree', '')
                self.actions.setdefault(short, (f.u32(self.body, at + 4), f.u32(self.body, at + 8),
                                                f.u32(self.body, at + 0x10)))
                self.scripts.setdefault(short, f.u32(self.body, at + 0xC))
        mb, mr = f.archive(model)
        root = next(off for n, off in mr.items()
                    if n.endswith('_joint') and 'matanim' not in n and 'shapeanim' not in n)
        self.joints, self.flags = [], []
        game_joints(mb, root, -1, self.joints, self.flags)
        # A hurtbox's bone is a part (fp->parts): ftParts_SetupParts numbers the joints in
        # that order but leaves the kind's reserved parts (PlCo's ftLoadCommonData + 0x14,
        # Kirby's hats) empty.
        reserved = reserved_parts(co, kind)
        self.part_joint, j = {}, 0
        for part in range(len(self.joints) + len(reserved)):
            if part not in reserved:
                self.part_joint[part] = j
                j += 1
        assert all(h[0] in self.part_joint for h in self.hurtboxes), prefix
        # TransN, the root motion's joint: PlCo's parts table (ftLoadCommonData + 0x10) maps
        # the common parts to the kind's (ftParts_GetBoneIndex). Mewtwo's is 2, not 1. Its
        # parts_num is every joint and every reserved part, as ftParts_SetupParts checks.
        table = f.u32(co[0], f.u32(co[0], co[1]['ftLoadCommonData'] + 0x10) + kind * 4)
        assert f.u32(co[0], table + 8) == len(self.joints) + len(reserved), prefix
        self.transn = self.part_joint[co[0][f.u32(co[0], table + 4) + TRANSN]]
        self.anims = {}

    def anim(self, move):
        """(frames, curves by (joint, track kind), root motion) for an action."""
        if move not in self.anims:
            off, size, flags = self.actions[move]
            ab, ar = f.archive(self.aj[off:off + size])
            tree = next(o for n, o in ar.items() if n.endswith('figatree'))
            frames = int(f.f32(ab, tree + 8))
            nodes, tracks = f.u32(ab, tree + 0xC), f.u32(ab, tree + 0x10)
            counts, i = [], 0
            while ab[nodes + i] != 0xFF and i < len(self.joints) + 2:
                counts.append(ab[nodes + i])
                i += 1
            curves, t = {}, 0
            for j, c in enumerate(counts):
                for _ in range(c):
                    at = tracks + t * 0xC
                    length, = struct.unpack_from('>H', ab, at)
                    kind, vfmt, tfmt, data = ab[at + 4], ab[at + 5], ab[at + 6], f.u32(ab, at + 8)
                    curves[(j, kind)] = f.curve(ab[data:data + length], vfmt, tfmt, frames)
                    t += 1
            self.anims[move] = (frames, curves, bool(flags & ROOT_MOTION))
        return self.anims[move]

    def transn_y(self, move, frame):
        """TransN's animated height at a frame, before the model scale."""
        frames, curves, _ = self.anim(move)
        c = curves.get((self.transn, 6))
        return c[min(frame, len(c) - 1)] if c else self.joints[self.transn][3][1]

    def world(self, move, frame):
        """Each joint's world matrix, TopN's at the origin, posed at a frame of an action."""
        frames, curves, root_motion = self.anim(move)
        frame = min(frame, frames)
        world, scl = [None] * len(self.joints), [None] * len(self.joints)
        for j, (parent, r, s, tv) in enumerate(self.joints):
            def g(kind, default):
                c = curves.get((j, kind))
                return c[min(frame, len(c) - 1)] if c else default
            rr = (g(1, r[0]), g(2, r[1]), g(3, r[2]))
            tt = [g(5, tv[0]), g(6, tv[1]), g(7, tv[2])]
            ss = (g(8, s[0]), g(9, s[1]), g(10, s[2]))
            if j == self.transn and root_motion:
                tt = [0, 0, 0]  # ftAnim_8006E054 takes it out as velocity.
            if j == 0:
                ss, rr, tt = (self.scale,) * 3, (0, 0, 0), [0, 0, 0]
            ps = scl[parent] if parent >= 0 else None  # As laser_heights.Fighter.world scales.
            if self.flags[j] & 8:
                scl[j] = ps
            else:
                scl[j] = ss if ps is None else tuple(a * b for a, b in zip(ss, ps))
            m = pose.local(tt, rr, ss)
            if ps is not None:
                for i in range(3):
                    for k in range(3):
                        m[i][k] *= ps[k] / ps[i]
            world[j] = m if parent < 0 else pose.mul(world[parent], m)
        return world

    def part(self, part, move, frame):
        """A part's (fp->parts) world matrix, posed at a frame of an action."""
        return self.world(move, frame)[self.part_joint[part]]

    def top(self, move, frame):
        """The top of the highest hurtbox above TopN, posed at a frame of an action."""
        world = self.world(move, frame)
        best = None
        for bone, _, _, ax, ay, az, bx, by, bz, radius in self.hurtboxes:
            m = world[self.part_joint[bone]]
            ends = [m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3] for x, y, z in ((ax, ay, az), (bx, by, bz))]
            reach = radius * (m[1][0] ** 2 + m[1][1] ** 2 + m[1][2] ** 2) ** .5
            top = max(ends) + reach
            best = top if best is None else max(best, top)
        return best

    def pose_at(self, move, after, frame):
        """The action and frame shown `frame` frames into `move`, which ends in `after`."""
        frames = self.anim(move)[0]
        if frame < frames:
            return move, frame
        loop = self.anim(after)[0]
        return after, (frame - frames) % max(loop, 1)

    def walk(self, heights, move, after, floor):
        """The highest top over a jump: heights[k] is TopN after airborne frame k, from
        frame 1, above where the jump started; frame k shows the animation's frame k - 1.
        A hop lands back on its floor. A jump in the air has none under it, and some dip
        before they rise, so it goes until it's fallen past where any top could reach."""
        best, peak = None, 0.
        for k in range(1, len(heights)):
            peak = max(peak, heights[k])
            if (floor and k > 1 and heights[k] < 0) or heights[k] < peak - FALLEN:
                break
            action, frame = self.pose_at(move, after, k - 1)
            top = heights[k] + self.top(action, frame)
            if best is None or top > best[0]:
                best = (top, k)
        return best

    def gravity_walk(self, v, first_gravity):
        """TopN after each frame from speed v: gravity before each move, but for a hop's first."""
        g, terminal = self.attr['gravity'], self.attr['terminal']
        y, out = 0., [0.]
        for k in range(1, LAND_FRAMES):
            if k > 1 or first_gravity:
                v = max(v - g, -terminal)
            y += v
            out.append(y)
        return out

    def hop(self, v):
        return self.walk(self.gravity_walk(v, False), 'JumpF', 'Fall', True)

    def double_jump(self):
        a = self.attr
        if not self.anim('JumpAerialF')[2]:
            return self.walk(self.gravity_walk(a['jump_v'] * a['air_jump_mult'], True), 'JumpAerialF', 'FallAerial',
                             False)
        # Root motion: each frame's speed is TransN's change, then FallAerial's gravity from the last.
        frames = self.anim('JumpAerialF')[0]
        g, terminal = a['gravity'], a['terminal']
        y, v, out = 0., 0., [0.]
        for k in range(1, LAND_FRAMES):
            if k == 1:
                v = 0.
            elif k - 1 < frames:
                v = (self.transn_y('JumpAerialF', k - 1) - self.transn_y('JumpAerialF', k - 2)) * self.scale
            else:
                v = max(v - g, -terminal)
            y += v
            out.append(y)
        return self.walk(out, 'JumpAerialF', 'FallAerial', False)

    def multi_jump(self, n):
        """Kirby's or Jigglypuff's nth jump in the air, from 1."""
        return self.walk(self.gravity_walk(self.multi[n - 1], True), f'JumpAerialF{n}', 'FallAerial', False)


def measure(iso, attrs=None):
    """{kind: (short hop, full hop, double jump)} and {kind: [jumps in the air]}: the top's
    highest above where each jump started. `attrs`, a dict if given, gets each kind's jump
    attributes (Fighter.attr: jump_v, hop_v, air_jump_mult, gravity, terminal), and Kirby's
    and Jigglypuff's also their five jumps in the air's speeds (multi)."""
    tops, multi = {}, {}
    co = f.archive(f.read_file(iso, 'PlCo.dat'))
    for kind, prefix in enumerate(CAST):
        if prefix is None:
            continue
        ft = Fighter(iso, prefix, kind, co)
        a = ft.attr
        if kind in (KIRBY, JIGGLYPUFF):
            multi[kind] = [ft.multi_jump(n)[0] for n in range(1, MULTI_JUMPS + 1)]
            dj = multi[kind][0]
            a = dict(a, multi=ft.multi)
        else:
            dj = ft.double_jump()[0]
        tops[kind] = (ft.hop(a['hop_v'])[0], ft.hop(a['jump_v'])[0], dj)
        if attrs is not None:
            attrs[kind] = a
    tops[NANA] = tops[POPO]
    if attrs is not None:
        attrs[NANA] = attrs[POPO]
    return tops, multi


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else 'melee.iso'
    with open(path, 'rb') as iso:
        tops, multi = measure(iso)
    print('static const float JumpTops[FTKIND_ROY + 1][3] = {')
    for kind in range(len(CAST)):
        sh, fh, dj = tops[kind]
        print(f'    {{{sh:.4f}f, {fh:.4f}f, {dj:.4f}f}}, // {NAMES[kind]}')
    print('};')
    print('static const float MultiJumpTops[2][JUMP_LINES_MULTI] = {')
    for kind in (KIRBY, JIGGLYPUFF):
        print('    {' + ', '.join(f'{v:.4f}f' for v in multi[kind]) + f'}}, // {NAMES[kind]}')
    print('};')


if __name__ == '__main__':
    main()
