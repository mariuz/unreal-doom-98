# How much of each map '98 draws as built surfaces: the share of wall and flat uses whose texture
# has a role in Doom98::SurfaceRoleOf (Source/DoomUE/Private/Doom98Detail.cpp), and the names without
# one, most used first. The prefix lists below mirror that function: change both together.
#
#   python Tools/Art98/role_coverage.py Content/WADs/freedoom1.wad [Content/WADs/freedoom2.wad ...]
import struct, sys
from collections import Counter

LIGHT_WALLS = ('LITE', 'TEKLITE', 'AQLITE', 'COMP', 'FIRE', 'SFALL', 'BFALL')
LIGHT_FLATS = ('NUKAGE', 'LAVA', 'FWATER', 'BLOOD', 'GRNLITE', 'TLITE6')
LIGHT_FLATS_WHOLE = ('CEIL1_2', 'CEIL1_3', 'FLAT22', 'FLAT17', 'FLAT2', 'FLOOR1_7')
NONE_FIRST = ('SW1', 'SW2', 'STEP', 'MARBFAC', 'WOODGARG', 'WOODSKUL', 'BRICKLIT', 'STONGARG')
TECH = ('STARTAN', 'STARG', 'STARBR', 'BROWN', 'TEKWALL', 'TEKGREN', 'TEKBRON', 'GRAY', 'ICKWALL', 'SLADWALL', 'BRONZE', 'SPACEW', 'SILVER',
        'PIPEWAL', 'MC', 'BASE', 'AQSECT', 'AQTILE', 'AQPANL', 'AQMETL')
METAL = ('METAL', 'SUPPORT', 'SHAWN', 'PIPE', 'AQTRIM', 'AQSUPP', 'AQRUST', 'DOORSTOP', 'DOORTRAK')
MASONRY = ('BRICK', 'BIGBRIK', 'STONE', 'BSTONE', 'CEMENT', 'GSTONE', 'MARBLE', 'MARBGRAY', 'AQCONC', 'A-CONC', 'ASHWALL', 'ZIMMER')
WOOD = ('WOOD', 'PANEL', 'PANBORD', 'PANCASE', 'PANBOOK')
FLATS = ('FLOOR', 'FLAT', 'CEIL', 'MFLR', 'CONS', 'DEM1', 'STEP', 'AQF', 'SFLR', 'SLIME')


def role(name, flat):
    # M13: only the sky keeps the WAD's picture; every other name has a role (an unknown one is a
    # tech wall or a plated floor)
    return 0 if name in ('', '-') or name.startswith('F_SKY') or (not flat and name.startswith('SKY')) else 1


def role_before_m13(name, flat):
    if name.startswith(('NUKAGE', 'FWATER', 'SWATER', 'BLOOD', 'LAVA', 'SLIME0', 'SFALL', 'BFALL', 'WFALL')) and not name.startswith('SLIME09'):
        return 8
    if name.startswith('COMP'):
        return 9
    if (name.startswith(('TLITE', 'GRNLITE')) or name in LIGHT_FLATS_WHOLE) if flat else name.startswith(('LITE', 'TEKLITE', 'AQLITE')):
        return 10
    if flat:
        if name in LIGHT_FLATS_WHOLE or name.startswith(LIGHT_FLATS):
            return 0
        if name.startswith(('RROCK', 'GRNROCK', 'ROCK', 'GRASS')):
            return 7
        if name.startswith('FCGRATE'):
            return 5
        if name.startswith('CRATOP'):
            return 4
        return 5 if name.startswith(FLATS) else 0
    if name.startswith(LIGHT_WALLS):
        return 0
    if name.startswith(('DOORSTOP', 'DOORTRAK', 'STEP', 'PLAT', 'EGSUPRT')):
        return 2
    if name.startswith(('A-DBRI', 'A-PBRK', 'A-BRIC')):
        return 3
    if name.startswith(('BIGDOOR', 'AQDOOR', 'SPCDOOR', 'EXITDOOR')) or (name.startswith('DOOR') and not name.startswith(('DOORBLU', 'DOORRED', 'DOORYEL'))):
        return 6
    if name.startswith('CRAT'):
        return 4
    if name.startswith(('ROCK', 'SP_ROCK', 'TANROCK', 'A-DROCK', 'STONE', 'AQDIRT', 'SP_HOT', 'CRACKLE', 'REDWALL', 'SKIN', 'SKSNAKE', 'SKSPINE', 'SKULWALL', 'SLOPPY')):
        return 7
    if name.startswith(('NUKE', 'MIDGRATE', 'MIDBARS', 'MIDSPACE', 'MIDBRN')):
        return 2
    if name.startswith(('BROVINE', 'GSTVINE', 'ASPHALT')):
        return 3
    if name.startswith(('A-CAMO', 'AMOD')):
        return 1
    if name.startswith(NONE_FIRST):
        return 0
    for number, prefixes in ((1, TECH), (2, METAL), (3, MASONRY), (4, WOOD)):
        if name.startswith(prefixes):
            return number
    return 0


def maps(path):
    data = open(path, 'rb').read()
    count, offset = struct.unpack_from('<ii', data, 4)
    lumps = [(struct.unpack_from('<ii', data, offset + i * 16), data[offset + i * 16 + 8:offset + i * 16 + 16].rstrip(b'\0').decode('latin1')) for i in range(count)]
    for i, (_, name) in enumerate(lumps):
        if i + 8 < count and lumps[i + 1][1] == 'THINGS' and lumps[i + 3][1] == 'SIDEDEFS':
            (sp, ss), (cp, cs) = lumps[i + 3][0], lumps[i + 8][0]
            walls, flats = Counter(), Counter()
            for k in range(sp, sp + ss, 30):
                for o in (4, 12, 20):
                    t = data[k + o:k + o + 8].rstrip(b'\0').decode('latin1').upper()
                    if t != '-':
                        walls[t] += 1
            for k in range(cp, cp + cs, 26):
                for o in (4, 12):
                    t = data[k + o:k + o + 8].rstrip(b'\0').decode('latin1').upper()
                    if t != 'F_SKY1':
                        flats[t] += 1
            yield name, walls, flats


total_w = total_wr = total_f = total_fr = 0
unknown_w, unknown_f = Counter(), Counter()
for path in sys.argv[1:]:
    for name, walls, flats in maps(path):
        w, wr = sum(walls.values()), sum(n for t, n in walls.items() if role(t, False))
        f, fr = sum(flats.values()), sum(n for t, n in flats.items() if role(t, True))
        total_w += w; total_wr += wr; total_f += f; total_fr += fr
        for t, n in walls.items():
            if not role(t, False):
                unknown_w[t] += n
        for t, n in flats.items():
            if not role(t, True):
                unknown_f[t] += n
        print('%-6s walls %3d%%  flats %3d%%' % (name, 100 * wr // max(w, 1), 100 * fr // max(f, 1)))
print('all    walls %3d%%  flats %3d%%' % (100 * total_wr // max(total_w, 1), 100 * total_fr // max(total_f, 1)))
print('walls without a role:', ', '.join('%s %d' % kv for kv in unknown_w.most_common(60)))
print('flats without a role:', ', '.join('%s %d' % kv for kv in unknown_f.most_common(40)))
