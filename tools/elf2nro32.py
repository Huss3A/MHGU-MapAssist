#!/usr/bin/env python3
"""ELF32 (AArch32, linked with plugin.ld: text / rodata / data PT_LOADs at page-aligned vaddrs from 0) -> .nro.
The image is the segments laid out at their vaddrs; the NRO header (0x10..0x80, space reserved by crt0.s) is filled in:
magic NRO0, size, segment offsets/sizes, bss size, and the module ID (build ID, +0x40, 32 bytes) = SHA-1 of the image
(header zone zeroed) + 12 zero bytes, so every plugin has its own non-zero build ID (an all-zero ID makes loaders/emulators treat plugins as the same module). Usage: elf2nro32.py in.elf out.nro"""
import struct, sys, hashlib

def main(src, dst):
    e = open(src, 'rb').read()
    assert e[:4] == b'\x7fELF' and e[4] == 1, 'not ELF32'
    phoff, = struct.unpack_from('<I', e, 0x1C)
    phentsize, phnum = struct.unpack_from('<HH', e, 0x2A)
    loads = []
    for i in range(phnum):
        t, off, va, pa, fsz, msz, fl, al = struct.unpack_from('<8I', e, phoff + i * phentsize)
        if t == 1:
            loads.append((va, off, fsz, msz, fl))
    loads.sort()
    assert len(loads) == 3, 'expected text/rodata/data PT_LOADs, got %d' % len(loads)
    pg = lambda v: (v + 0xFFF) & ~0xFFF
    end = max(va + fsz for va, off, fsz, msz, fl in loads)
    img = bytearray(pg(end))
    for va, off, fsz, msz, fl in loads:
        img[va:va + fsz] = e[off:off + fsz]
    (tv, _, tf, _, _), (rv, _, rf, _, _), (dv, _, df, dm, _) = loads
    assert tv == 0 and img[4:8] != b'\0\0\0\0', 'text must start at 0 with the MOD0 offset at +4'
    bss = pg(dv + dm) - pg(dv + df)
    hdr = bytearray(0x70)
    hdr[0:4] = b'NRO0'
    struct.pack_into('<IIII', hdr, 4, 0, len(img), 0, 0)         # version, size, flags (+0x14..+0x20)
    struct.pack_into('<IIIIII', hdr, 0x10, tv, pg(tf), rv, pg(rf), dv, pg(df))  # +0x20.. segments
    struct.pack_into('<I', hdr, 0x28, bss)                       # +0x38 bss size
    img[0x10:0x80] = hdr
    sha = hashlib.sha1(bytes(img)).digest()                      # image with the build-ID bytes still zero: depends on content only
    img[0x40:0x60] = sha + bytes(12)                            # NroHeader.module_id (build ID)
    open(dst, 'wb').write(img)
    print('wrote %s: %d bytes, bss %#x, build id %s' % (dst, len(img), bss, sha.hex()))

if __name__ == '__main__':
    main(*sys.argv[1:3])
