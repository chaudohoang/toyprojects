#!/usr/bin/env python3
"""voice.pak tool for the Voice-over mod (YVP1 format), reverse-engineered
from voice-over.aarch64.o and VERIFIED against the real 567 MB pak
(5344/5345 clips decode to valid RIFF/WAVE).

Pak layout:
    "YVP1"              4 bytes magic
    count              u32, number of clips
    index[count]       each 16 bytes: { u64 name_hash, u32 offset, u32 size }
                       sorted by name_hash (binary-searched at runtime)
    ...clip data...    each clip encrypted in place

name_hash = FNV-1a 64-bit of the lowercased clip name (e.g. "card-5", "text-10").
    basis = 0xcbf29ce484222325, prime = 0x100000001b3

Per-clip encryption (stream cipher, NO SHA-256 needed at runtime -- the mod's
SHA-256 over a fixed block collapses to one constant):
    seed0 = CONST ^ name_hash,   CONST = 0xf0ed2f80a0c8172f
    for each 8-byte block k (k=0,1,2,...):
        s = seed0 + (k+1)*GAMMA           (mod 2^64)
        keystream[8k .. 8k+7] = splitmix64_mix(s)   (little-endian)
        plaintext = ciphertext XOR keystream
    GAMMA = 0x9e3779b97f4a7c15
    splitmix64_mix(z): z=(z^z>>30)*0xbf58476d1ce4e5b9; z=(z^z>>27)*0x94d049bb133111eb; z^z>>31

Usage:
    python voice-pak-tool.py list  <voice.pak>
    python voice-pak-tool.py x     <voice.pak> <out_dir>      # extract all clips
    python voice-pak-tool.py hash  <name>                     # print FNV-1a hash
"""
import struct, sys, os

M = (1 << 64) - 1
GAMMA = 0x9e3779b97f4a7c15
CONST = 0xf0ed2f80a0c8172f

def fnv1a(name):
    h = 0xcbf29ce484222325
    for ch in name.lower().encode('latin1'):
        h = ((h ^ ch) * 0x100000001b3) & M
    return h

def mix(z):
    z &= M
    z = ((z ^ (z >> 30)) * 0xbf58476d1ce4e5b9) & M
    z = ((z ^ (z >> 27)) * 0x94d049bb133111eb) & M
    return z ^ (z >> 31)

def decrypt(buf, name_hash):
    s = (CONST ^ name_hash) & M
    out = bytearray(buf)
    for i in range(0, len(out), 8):
        s = (s + GAMMA) & M
        ks = struct.pack('<Q', mix(s))
        for j in range(8):
            if i + j < len(out):
                out[i + j] ^= ks[j]
    return bytes(out)

def read_index(f):
    assert f.read(4) == b'YVP1', "not a YVP1 pak"
    count = struct.unpack('<I', f.read(4))[0]
    idx = f.read(count * 16)
    return [struct.unpack_from('<QII', idx, i * 16) for i in range(count)]

def main():
    if len(sys.argv) < 2:
        print(__doc__); return
    cmd = sys.argv[1]
    if cmd == 'hash':
        print("%016x" % fnv1a(sys.argv[2])); return
    f = open(sys.argv[2], 'rb')
    entries = read_index(f)
    if cmd == 'list':
        for h, off, size in entries[:40]:
            print("%016x  off=%d size=%d" % (h, off, size))
        print("... %d clips total" % len(entries))
    elif cmd == 'x':
        out = sys.argv[3]; os.makedirs(out, exist_ok=True)
        ok = 0
        for n, (h, off, size) in enumerate(entries):
            f.seek(off)
            data = decrypt(f.read(size), h)
            valid = data[:4] == b'RIFF' and data[8:12] == b'WAVE'
            ok += valid
            open(os.path.join(out, "%016x.wav" % h), 'wb').write(data)
        print("extracted %d clips, %d valid WAV -> %s" % (len(entries), ok, out))

if __name__ == '__main__':
    main()
