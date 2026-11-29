"""Add (or replace) a mod inside a YFM Re-Decomp Android APK.

    python -I add_mod_to_apk.py <in.apk> <out-unsigned.apk> <mod folder> [--buildid NEW] [--files a,b,...]

What it does, entry by entry, without unpacking the 2 GB APK:
  * copies every entry raw (no recompression), except the old signature files
    (uber-apk-signer signs again and zipaligns);
  * writes the mod's files under assets/build/files/mods/<id>/ and lists them in
    assets/build/files.txt, which the app unpacks from (src/pc/platform/android.c);
  * with --buildid, sets assets/build/buildid to NEW and adds
    assets/build/symbols/NEW.txt as a copy of the old build's table. The app only
    unpacks build/files again when the buildid differs from the one it unpacked,
    so without a new id an APK installed over the old app keeps the old mods.
    The binary is unchanged, so the identical table lets save states of the old id
    carry over (state.c relocates by name and finds nothing moved).

By default the mod's files are mod.json and <library>.aarch64.o (what the other
Android mods ship). The APK must stay under 4 GB and 65535 entries (no ZIP64).
"""
import json
import os
import struct
import sys
import zipfile
import zlib

DROP = {"META-INF/ANDROIDD.SF", "META-INF/ANDROIDD.RSA", "META-INF/MANIFEST.MF",
        "META-INF/CERT.SF", "META-INF/CERT.RSA"}
CHUNK = 1 << 22


def dos(dt):
    return (dt[3] << 11 | dt[4] << 5 | dt[5] // 2), ((dt[0] - 1980) << 9 | dt[1] << 5 | dt[2])


def main():
    args = sys.argv[1:]
    buildid = None
    files = None
    if "--buildid" in args:
        i = args.index("--buildid"); buildid = args[i + 1]; del args[i:i + 2]
        int(buildid, 16)  # the app reads it as hex
    if "--files" in args:
        i = args.index("--files"); files = args[i + 1].split(","); del args[i:i + 2]
    src_path, out_path, mod_dir = args

    manifest = json.load(open(os.path.join(mod_dir, "mod.json"), encoding="utf-8-sig"))
    mod_id = manifest.get("id") or os.path.basename(os.path.normpath(mod_dir))
    library = manifest.get("library")
    if files is None:
        files = ["mod.json"] + ([library + ".aarch64.o"] if library else [])
    adds = {}   # entry name -> bytes
    for f in files:
        adds["assets/build/files/mods/%s/%s" % (mod_id, f)] = open(os.path.join(mod_dir, f), "rb").read()

    zin = zipfile.ZipFile(src_path)
    names = set(zin.namelist())
    index = zin.read("assets/build/files.txt").decode("utf-8")
    # files.txt must list exactly what is under assets/build/files/: one line the APK has no entry for makes
    # the app's unpack fail, so it never records the buildid and unpacks everything again at every start,
    # and an entry it does not list is never unpacked (an APK whose cardshop was swapped from v1.2.0 to
    # v1.4.2 kept listing v1.2.0). Keep the old order for lines that are right, drop the stale ones, then
    # add what is present but unlisted, then this mod.
    prefix = "assets/build/files/"
    present = [n[len(prefix):] for n in zin.namelist() if n.startswith(prefix) and not n.endswith("/")]
    present_set = set(present)
    old_lines = [l for l in index.splitlines() if l]
    stale = [l for l in old_lines if l not in present_set]
    lines = [l for l in old_lines if l in present_set and not l.startswith("mods/%s/" % mod_id)]
    listed = set(lines)
    unlisted = [p for p in present if p not in listed and not p.startswith("mods/%s/" % mod_id)]
    lines += unlisted
    lines += ["mods/%s/%s" % (mod_id, f) for f in files]
    if stale or unlisted:
        print("files.txt fixed: %d stale lines dropped (%s), %d unlisted files added (%s)" % (
            len(stale), sorted(set(l.split("/")[1] if l.startswith("mods/") else l for l in stale))[:5],
            len(unlisted), sorted(set(p.split("/")[1] if p.startswith("mods/") else p for p in unlisted))[:5]))
    replace = {"assets/build/files.txt": ("\n".join(lines) + "\n").encode("utf-8")}
    old_id = zin.read("assets/build/buildid")
    if buildid:
        old = old_id.decode().strip()
        replace["assets/build/buildid"] = old_id.replace(old.encode(), buildid.encode())
        adds["assets/build/symbols/%s.txt" % buildid] = zin.read("assets/build/symbols/%s.txt" % old)
    for name in list(adds):
        if name in names:          # a mod already there: replace in place
            replace[name] = adds.pop(name)

    infos = sorted(zin.infolist(), key=lambda i: i.header_offset)
    src = open(src_path, "rb")
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    out = open(out_path, "wb")
    central = []
    counts = {"copied": 0, "replaced": 0, "added": 0, "dropped": 0}

    def write_new(name, raw, template=None):
        comp = zlib.compressobj(9, zlib.DEFLATED, -15)
        data = comp.compress(raw) + comp.flush()
        crc = zlib.crc32(raw) & 0xffffffff
        dt = template.date_time if template else (2026, 1, 1, 0, 0, 0)
        t, d = dos(dt)
        fn = name.encode("utf-8")
        offset = out.tell()
        ver = template.extract_version if template else 20
        out.write(struct.pack("<IHHHHHIIIHH", 0x04034b50, ver, 0, zipfile.ZIP_DEFLATED, t, d,
                              crc, len(data), len(raw), len(fn), 0))
        out.write(fn)
        out.write(data)
        central.append((name, offset, zipfile.ZIP_DEFLATED, crc, len(data), len(raw), 0, t, d,
                        template.create_version if template else 20, ver,
                        template.internal_attr if template else 0,
                        template.external_attr if template else 0))

    for info in infos:
        name = info.filename
        if name in DROP:
            counts["dropped"] += 1
            continue
        if name in replace:
            write_new(name, replace[name], info)
            counts["replaced"] += 1
            continue
        src.seek(info.header_offset)
        lh = src.read(30)
        assert lh[:4] == b"PK\x03\x04", "bad local header at %d" % info.header_offset
        fn_len, ex_len = struct.unpack_from("<HH", lh, 26)
        fn = name.encode("utf-8")
        flags = info.flag_bits & ~0x8      # sizes go in the header, no data descriptor
        t, d = dos(info.date_time)
        offset = out.tell()
        out.write(struct.pack("<IHHHHHIIIHH", 0x04034b50, info.extract_version, flags, info.compress_type,
                              t, d, info.CRC, info.compress_size, info.file_size, len(fn), 0))
        out.write(fn)
        src.seek(info.header_offset + 30 + fn_len + ex_len)
        left = info.compress_size
        while left > 0:
            b = src.read(min(CHUNK, left))
            if not b:
                raise IOError("short read in " + name)
            out.write(b)
            left -= len(b)
        central.append((name, offset, info.compress_type, info.CRC, info.compress_size, info.file_size, flags,
                        t, d, info.create_version, info.extract_version, info.internal_attr, info.external_attr))
        counts["copied"] += 1

    for name, raw in adds.items():
        write_new(name, raw)
        counts["added"] += 1

    cd_start = out.tell()
    for (name, offset, ctype, crc, csize, usize, flags, t, d, cver, ever, iattr, eattr) in central:
        fn = name.encode("utf-8")
        out.write(struct.pack("<IHHHHHHIIIHHHHHII", 0x02014b50, cver, ever, flags, ctype, t, d, crc, csize, usize,
                              len(fn), 0, 0, 0, iattr, eattr, offset))
        out.write(fn)
    cd_size = out.tell() - cd_start
    if len(central) > 0xFFFF or cd_start > 0xFFFFFFFF:
        raise SystemExit("too big for a ZIP without ZIP64")
    out.write(struct.pack("<IHHHHIIH", 0x06054b50, 0, 0, len(central), len(central), cd_size, cd_start, 0))
    out.close()
    src.close()
    print("mod %s: %s" % (mod_id, ", ".join(files)))
    print(", ".join("%s=%d" % kv for kv in counts.items()), "total=%d" % len(central))
    if buildid:
        print("buildid %s -> %s" % (old_id.decode().strip(), buildid))
    print("output:", out_path, os.path.getsize(out_path), "bytes")


if __name__ == "__main__":
    main()
