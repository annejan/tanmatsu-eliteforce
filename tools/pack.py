#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
"""Makes the one pak that the badge reads, for some missions, from the paks of the game.

    pack.py <folder of the game's paks> <out.pk3> <folder with log.txt, tex.raw and snd.raw> <mission>...

    pack.py --maps <folder of the game's paks> <file with missions>: those that are there; it fails when the game is not the full one

tools/make-data.sh makes that folder: the log of a PC run with fs_debug 1, the textures from EF_TEXOUT and the sounds from EF_SNDOUT.
Without a snd.raw this program writes only the list of the sounds, sounds.txt.

What goes in: every file that the run opened, the scripts and speech of the missions, and the texts. Pictures do not go in
as pictures: textures.bin has them as they lie in the badge's memory (halved, 4 bits a texel, all smaller levels). The models
of the crew (.mdr) are not compressed, so that the badge reads their poses in place (qcommon/ef_card.c).
"""
import os
import re
import struct
import sys
import zipfile

# The campaign: FS_NeedFullGame() of the app (patches/engine.patch) looks for the same maps
CAMPAIGN = ("tutorial borg1 borg2 borg3 borg4 borg5 borg6 dn1 dn2 dn3 dn4 dn5 dn6 dn8 forge1 forge2 forge3 forge4 forge5 forgeboss "
            "scav1 scav2 scav3 scav3b scav4 scav5 scavboss stasis1 stasis2 stasis3 voy1 voy2 voy3 voy4 voy5 voy6 voy7 voy8 voy9 "
            "voy13 voy14 voy15 voy16 voy17 voy20").split()


def game_paks(folder):  # pak3.pk3 is of the expansion pack
    names = [os.path.join(folder, f"pak{i}.pk3") for i in range(4)]
    return [n for n in names if os.path.exists(n)]


if sys.argv[1] == "--maps":
    there = set(n.lower() for p in game_paks(sys.argv[2]) for n in zipfile.ZipFile(p).namelist())
    gone = [m for m in CAMPAIGN if f"maps/{m}.bsp" not in there]
    if gone:
        sys.exit("This is not the full game: it has no " + ", ".join(gone))
    print(*[m for m in open(sys.argv[3]).read().split() if f"maps/{m}.bsp" in there])
    sys.exit()

paks, out, work, missions = sys.argv[1], sys.argv[2], sys.argv[3], [m.lower() for m in sys.argv[4:]]
# BESIDE=<pak>:<pak>...: a pak next to those, with only what they lack. pak1.pk3 has textures1.bin and sounds1.bin, and so on.
beside = [zipfile.ZipFile(n) for n in os.environ.get("BESIDE", "").split(":") if n]
number = os.path.basename(out)[3] if beside and out != "-" else ""
# EVERYTHING=1: all files of the game that a mission could ask for, not only what the run opened. A picture that the run did not
# load goes in as it is: the badge can make a texture of it, in more time.
everything = bool(os.environ.get("EVERYTHING"))
# LEAVE_OUT=<regular expression>: for a small pak. Sounds of these names play in silence, other files are not there.
# STORED=<mission,...>: only these maps are not compressed (all of them without it)
leave_out = re.compile(os.environ.get("LEAVE_OUT") or "^$")
has = set(n.lower() for z in beside for n in z.namelist())


def ready_in(name, head, key):
    found = set()
    for z in beside:
        n = name + os.path.basename(z.filename)[3].replace("0", "") + ".bin"
        data = z.read(n) if n in z.namelist() else bytes(8)
        for i in range(struct.unpack_from("<I", data, 4)[0]):
            found.add(key(head.unpack_from(data, 8 + i * head.size)))
    return found


log, textures, sounds = (os.path.join(work, n) for n in ("log.txt", "tex.raw", "snd.raw"))
where = {}  # name in lower case: (pak, entry); a later pak goes before an earlier one
for name in game_paks(paks):
    z = zipfile.ZipFile(name)
    for e in z.infolist():
        if not e.is_dir():
            where[e.filename.lower()] = (z, e)

opened = set(m.lower() for m in re.findall(r"FS_FOpenFileRead: (\S+) \(found in", open(log, errors="replace").read()))
PICTURE = (".tga", ".jpg", ".png", ".bmp", ".pcx")
want = set(n for n in where if n in opened and not n.endswith(PICTURE + (".bik", ".roq", ".qvm")))
for n in where:
    folders = n.split("/")
    if folders[0] == "scripts" and n.endswith(".shader"):
        want.add(n)
    elif folders[0] in ("ext_data", "strings") and "deutsch" not in n and "francais" not in n:
        want.add(n)
    elif folders[0] in ("real_scripts", "maps", "sound") and any(m in folders[1:-1] or folders[-1].split(".")[0] == m for m in (x.split("/")[-1] for x in missions)):
        if "vox_d" not in n and "deutsch" not in n and "francais" not in n:
            want.add(n)
    elif "/" not in n and n.endswith(".cfg") and n in opened:
        want.add(n)

OTHER_GAME = ("maps/", "real_scripts/", "models/players2/", "botfiles/", "demos/", "video/", "vm/", "env/", "levelshots/")  # Holomatch, unless the run opened it
if everything:
    for n in where:
        if "/" in n and not n.startswith(OTHER_GAME) and "vox_d" not in n and "deutsch" not in n and "francais" not in n and not n.endswith(PICTURE + (".bik", ".roq", ".qvm")):
            want.add(n)
want -= has
want -= set(n for n in want if leave_out.search(n) and not n.startswith("sound/"))
sound_files = [n for n in sorted(want) if n.startswith("sound/") and n.endswith((".wav", ".mp3"))]
if not os.path.exists(sounds):
    open(os.path.join(work, "sounds.txt"), "w").write("\n".join(sound_files) + "\n")
    sys.exit()


def fnv(name):
    h = 2166136261
    for c in name.lower().rsplit(".", 1)[0].encode():
        h = (h ^ c) * 16777619 & 0xFFFFFFFF
    return h


had = ready_in("sounds", struct.Struct("<Iiiif"), lambda h: None if h[1] >> 29 & 1 else h[0])
want -= set(n for n in sound_files if fnv(n) in had)

# sounds.bin: client/snd_mem.c, readySound_t. A chunk has 4096 samples and is a sndBuffer of the 32-bit build
SOUND, CHUNK = struct.Struct("<Iiiif"), 2048 + 4 + 4 + 4 + 16 * 4
data, at, found = open(sounds, "rb").read(), 0, {}
while at < len(data):
    h = SOUND.unpack_from(data, at)
    size = (h[3] + 3 & ~3) + (h[2] + 4095) // 4096 * CHUNK
    at += SOUND.size
    if h[0] not in had:
        found[h[0]] = (h, data[at:at + size])
    at += size
offset, heads, body = 8 + SOUND.size * len(found), b"", bytearray()
silent = set(fnv(n) for n in sound_files if leave_out.search(n))
for key in sorted(found):
    h, b = found[key]
    if key in silent:
        heads += SOUND.pack(h[0], 1 << 29, *h[2:])
        continue
    heads += SOUND.pack(h[0], offset + len(body), *h[2:])
    body += b
soundbin = struct.pack("<4sI", b"EFS1", len(found)) + heads + bytes(body)
want -= set(n for n in sound_files if fnv(n) in found)

# textures.bin: magic, count, the heads sorted by name and flags, the bytes. renderergl1/tr_image.c, readyImage_t
HEAD = struct.Struct("<IIHHHHii5B3xI")
data, at, images = open(textures, "rb").read(), 0, {}
had = ready_in("textures", HEAD, lambda h: h[:2])
while at < len(data):
    h = HEAD.unpack_from(data, at)
    at += HEAD.size
    if h[:2] not in had:
        images.setdefault((h[0], h[1]), (h, data[at:at + h[-1]]))
    at += h[-1]
offset, heads, body = 8 + HEAD.size * len(images), b"", b""
for key in sorted(images):
    h, b = images[key]
    heads += HEAD.pack(*h[:7], offset + len(body), *h[8:])
    body += b + bytes(-len(b) % 4)
ready = struct.pack("<4sI", b"EFT1", len(images)) + heads + body

if everything:
    names = set(k[0] for k in images) | set(k[0] for k in had)

    def full(name):
        h = 2166136261
        for c in name.encode():
            h = (h ^ c) * 16777619 & 0xFFFFFFFF
        return h
    for n in where:
        if n.endswith(PICTURE) and n not in has and not n.startswith(OTHER_GAME[:-1]):
            stem = n.rsplit(".", 1)[0]
            if not any(full(stem + e) in names for e in PICTURE + ("",)):
                want.add(n)

STORED = (".mdr", ".mp3", ".bin", ".bsp")  # maps: their parts are read in another order than they lie in, 60 MB to unpack for 10
sizes = {}
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    def put(name, content):
        info = zipfile.ZipInfo(name, (2000, 9, 20, 0, 0, 0))
        stored = name.endswith(STORED) and not (name.endswith(".bsp") and os.environ.get("STORED") and name[5:-4] not in os.environ["STORED"].split(","))
        info.compress_type = zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED
        if info.compress_type == zipfile.ZIP_STORED:  # its bytes start at a sector of the card: an extra field fills up to there
            start = z.fp.tell() + 30 + len(name) + 4
            info.extra = struct.pack("<HH", 0xEF51, -start % 512) + bytes(-start % 512)
        z.writestr(info, content)
        kind = name.split("/")[0] if "/" in name else name
        kind = "poses and models of the crew" if name.endswith(".mdr") else kind
        n = sizes.setdefault(kind, [0, 0, 0])
        n[0] += 1
        n[1] += len(content)
        n[2] += z.getinfo(name).compress_size
    put(f"textures{number}.bin", ready)
    put(f"sounds{number}.bin", soundbin)
    for m in missions:  # the sum of the map, from the header of its way points: qcommon/cm_load.c, CM_MapChecksum()
        if f"maps/{m}.sum" not in has and f"maps/{m}.nav" in where:
            z_, e = where[f"maps/{m}.nav"]
            put(f"maps/{m}.sum", z_.read(e)[4:8])
    for n in sorted(want):
        put(n, where[n][0].read(where[n][1]))
for k, (n, a, b) in sorted(sizes.items(), key=lambda x: -x[1][2]):
    print(f"{k:32} {n:5} files {a / 1e6:7.2f} MB, in the pak {b / 1e6:7.2f}")
print(f"{out}: {os.path.getsize(out) / 1e6:.2f} MB, {len(images)} textures, {len(found)} sounds")
