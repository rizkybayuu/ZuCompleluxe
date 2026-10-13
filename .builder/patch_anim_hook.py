"""patch_anim_hook.py - pasang dukungan animated WebP ke Zuma.exe.

Pemakaian: python patch_anim_hook.py <Zuma_in.exe> <Zuma_out.exe>
(Input boleh Zuma.exe vanilla ATAU hasil build_mod_exe.py. Patch memakai section baru '.anim'
 sehingga tidak bertabrakan dengan code/data cave mod lain. in dan out boleh file yang sama.)

Yang dilakukan:
 1. Validasi situs hook 0x0040726D dan prolog BitsChanged 0x0044CD10 (abort jika beda).
 2. Cari slot IAT LoadLibraryA & GetProcAddress dari import table.
 3. Tambah section '.anim' (RWX): 2 pointer (Anim_PreDraw, Anim_LoadImage), string, loader stub,
    cave PreDraw, cave LoadImage.
 4. Entry point -> loader stub (LoadLibrary zumawebp.dll + GetProcAddress x2) -> entry asli.
 5. 0x0040726D (5 byte) -> jmp cave PreDraw (Anim_PreDraw(Level*, DDImage*) sebelum DrawImage bg).
 6. SEMUA 'call 0x0049A660' (ImageLib::GetImage(string*, char)) di section kode diarahkan ke cave
    LoadImage: path berakhiran .webp -> Anim_LoadImage() membuat ImageLib::Image dari frame pertama;
    selain itu / gagal -> lanjut ke GetImage asli. Dengan ini levels.xml boleh memakai image="bg.webp".
"""
import struct, sys

HOOK_VA      = 0x0040726D
HOOK_EXPECT  = bytes.fromhex("8B474C" "6A00" "6A00" "50" "8BCE" "E8")
HOOK_RET_VA  = HOOK_VA + 5
BITS_VA      = 0x0044CD10
BITS_EXPECT  = bytes.fromhex("56" "8BF1" "E8")
LOADIMG_VA   = 0x0049A660          # ImageLib::GetImage(std::string*, char alpha) - cdecl
EXPECT_SITES = 6                   # dari decompile: 4 pemanggil luar + 2 internal

def align(v, a): return (v + a - 1) // a * a

def main(src, dst):
    d = bytearray(open(src, "rb").read())
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    assert d[pe:pe+4] == b"PE\0\0", "bukan PE"
    nsec, = struct.unpack_from("<H", d, pe + 6)
    optsz, = struct.unpack_from("<H", d, pe + 20)
    opt = pe + 24
    assert struct.unpack_from("<H", d, opt)[0] == 0x10B, "bukan PE32 (32-bit)"
    entry_rva, = struct.unpack_from("<I", d, opt + 16)
    base,      = struct.unpack_from("<I", d, opt + 28)
    sec_align, file_align = struct.unpack_from("<II", d, opt + 32)
    imp_rva, imp_sz = struct.unpack_from("<II", d, opt + 96 + 8)
    sec_tab = opt + optsz

    secs = []
    for i in range(nsec):
        o = sec_tab + i * 40
        vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", d, o + 8)
        chars, = struct.unpack_from("<I", d, o + 36)
        secs.append((vaddr, vsize, rsize, roff, chars))

    def rva2off(rva):
        for vaddr, vsize, rsize, roff, _ in secs:
            if vaddr <= rva < vaddr + max(vsize, rsize):
                return roff + rva - vaddr
        raise ValueError(f"RVA 0x{rva:x} di luar section")
    def va2off(va): return rva2off(va - base)

    # 1. Validasi situs hook
    got = bytes(d[va2off(HOOK_VA):va2off(HOOK_VA) + len(HOOK_EXPECT)])
    if got != HOOK_EXPECT:
        sys.exit(f"[ABORT] byte di 0x{HOOK_VA:08x} tidak cocok.\n  ada     : {got.hex(' ')}\n  harapan : {HOOK_EXPECT.hex(' ')}")
    got = bytes(d[va2off(BITS_VA):va2off(BITS_VA) + len(BITS_EXPECT)])
    if got != BITS_EXPECT:
        sys.exit(f"[ABORT] prolog BitsChanged 0x{BITS_VA:08x} tidak cocok: {got.hex(' ')}")
    print("[OK] situs hook & BitsChanged tervalidasi")

    # 1b. Cari semua 'call GetImage' (E8 rel32 -> LOADIMG_VA) di section kode
    sites = []                                   # (file_offset, va)
    for vaddr, vsize, rsize, roff, chars in secs:
        if not (chars & 0x20) or not rsize:      # IMAGE_SCN_CNT_CODE
            continue
        n = min(vsize, rsize) if vsize else rsize
        seg = bytes(d[roff:roff + n])
        i = seg.find(b"\xE8")
        while i != -1:
            if i + 5 <= n:
                rel, = struct.unpack_from("<i", seg, i + 1)
                va = base + vaddr + i
                if ((va + 5 + rel) & 0xFFFFFFFF) == LOADIMG_VA:
                    sites.append((roff + i, va))
            i = seg.find(b"\xE8", i + 1)
    if not sites:
        sys.exit(f"[ABORT] tidak ada 'call 0x{LOADIMG_VA:08x}' ditemukan - bukan Zuma.exe yang diharapkan")
    note = "" if len(sites) == EXPECT_SITES else f"  (WARN: diharapkan {EXPECT_SITES})"
    print(f"[OK] {len(sites)} call site GetImage ditemukan{note}")

    # 2. Cari IAT LoadLibraryA / GetProcAddress
    iat = {}
    p = rva2off(imp_rva)
    while True:
        oft, _, _, name_rva, ft = struct.unpack_from("<IIIII", d, p)
        if name_rva == 0 and ft == 0: break
        if d[rva2off(name_rva):rva2off(name_rva)+13].lower().startswith(b"kernel32.dll"):
            thunk = oft or ft
            i = 0
            while True:
                ent, = struct.unpack_from("<I", d, rva2off(thunk) + 4 * i)
                if ent == 0: break
                if not ent & 0x80000000:
                    o = rva2off(ent) + 2
                    nm = bytes(d[o:d.index(b"\0", o)])
                    if nm in (b"LoadLibraryA", b"GetProcAddress"):
                        iat[nm] = base + ft + 4 * i
                i += 1
        p += 20
    for need in (b"LoadLibraryA", b"GetProcAddress"):
        if need not in iat: sys.exit(f"[ABORT] {need.decode()} tidak ada di import table")
    print(f"[OK] IAT LoadLibraryA=0x{iat[b'LoadLibraryA']:08x} GetProcAddress=0x{iat[b'GetProcAddress']:08x}")

    # 3. Susun isi section .anim
    last = max(secs, key=lambda s: s[0])
    new_rva = align(last[0] + max(last[1], last[2]), sec_align)
    new_va = base + new_rva
    blob = bytearray()
    va_ptr  = new_va;              blob += b"\0\0\0\0"                      # ptr Anim_PreDraw
    va_ptr2 = new_va + len(blob);  blob += b"\0\0\0\0"                      # ptr Anim_LoadImage
    va_dll  = new_va + len(blob);  blob += b"zumawebp.dll\0"
    va_fn   = new_va + len(blob);  blob += b"Anim_PreDraw\0"
    va_fn2  = new_va + len(blob);  blob += b"Anim_LoadImage\0"
    while len(blob) % 16: blob += b"\xcc"

    # Loader stub (entry point baru)
    va_entry_stub = new_va + len(blob)
    s = bytearray()
    s += b"\x60\x9C"                                                        # pushad; pushfd
    s += b"\x68" + struct.pack("<I", va_dll)                                # push "zumawebp.dll"
    s += b"\xFF\x15" + struct.pack("<I", iat[b"LoadLibraryA"])              # call [LoadLibraryA]
    s += b"\x85\xC0"                                                        # test eax,eax
    jz = len(s); s += b"\x74\x00"                                           # jz skip
    s += b"\x89\xC6"                                                        # mov esi,eax (hModule)
    s += b"\x68" + struct.pack("<I", va_fn)                                 # push "Anim_PreDraw"
    s += b"\x56"                                                            # push esi
    s += b"\xFF\x15" + struct.pack("<I", iat[b"GetProcAddress"])            # call [GetProcAddress]
    s += b"\xA3" + struct.pack("<I", va_ptr)                                # mov [ptr],eax
    s += b"\x68" + struct.pack("<I", va_fn2)                                # push "Anim_LoadImage"
    s += b"\x56"                                                            # push esi
    s += b"\xFF\x15" + struct.pack("<I", iat[b"GetProcAddress"])            # call [GetProcAddress]
    s += b"\xA3" + struct.pack("<I", va_ptr2)                               # mov [ptr2],eax
    s[jz + 1] = len(s) - (jz + 2)
    s += b"\x9D\x61"                                                        # popfd; popad
    orig_entry = base + entry_rva
    s += b"\xE9" + struct.pack("<i", orig_entry - (va_entry_stub + len(s) + 5))
    blob += s
    while len(blob) % 16: blob += b"\xcc"

    # Cave PreDraw
    va_cave = new_va + len(blob)
    c = bytearray()
    c += b"\x60\x9C"                                                        # pushad; pushfd
    c += b"\x8B\x47\x4C"                                                    # mov eax,[edi+4Ch]  (DDImage*)
    c += b"\x50\x57"                                                        # push eax; push edi (Level*)
    c += b"\xA1" + struct.pack("<I", va_ptr)                                # mov eax,[ptr]
    c += b"\x85\xC0\x74\x02\xFF\xD0"                                        # test eax,eax; jz +2; call eax
    c += b"\x83\xC4\x08"                                                    # add esp,8 (cdecl)
    c += b"\x9D\x61"                                                        # popfd; popad
    c += b"\x8B\x47\x4C\x6A\x00"                                            # instruksi asli yang tertimpa
    c += b"\xE9" + struct.pack("<i", HOOK_RET_VA - (va_cave + len(c) + 5))
    blob += c
    while len(blob) % 16: blob += b"\xcc"

    # Cave LoadImage: cdecl, [esp+4]=string*, [esp+8]=alpha
    va_cave2 = new_va + len(blob)
    k = bytearray()
    k += b"\xA1" + struct.pack("<I", va_ptr2)                               # mov eax,[ptr2]
    k += b"\x85\xC0"                                                        # test eax,eax
    jz2 = len(k); k += b"\x74\x00"                                          # jz orig
    k += b"\xFF\x74\x24\x08"                                                # push [esp+8]  (alpha)
    k += b"\xFF\x74\x24\x08"                                                # push [esp+8]  (string*)
    k += b"\xFF\xD0"                                                        # call eax
    k += b"\x83\xC4\x08"                                                    # add esp,8
    k += b"\x85\xC0"                                                        # test eax,eax
    k += b"\x75\x05"                                                        # jnz done (lewati jmp 5 byte)
    k[jz2 + 1] = len(k) - (jz2 + 2)                                         # orig: di sini
    k += b"\xE9" + struct.pack("<i", LOADIMG_VA - (va_cave2 + len(k) + 5))  # jmp GetImage asli
    k += b"\xC3"                                                            # done: ret
    blob += k

    # 4. Tulis section (append di EOF) + header
    hdr_end = sec_tab + nsec * 40
    first_raw = min(s_[3] for s_ in secs if s_[3])
    assert hdr_end + 40 <= first_raw and not any(d[hdr_end:hdr_end + 40]), "tidak ada ruang untuk section header baru"
    raw_off = align(len(d), file_align)
    d += b"\0" * (raw_off - len(d))
    raw_size = align(len(blob), file_align)
    d += bytes(blob) + b"\0" * (raw_size - len(blob))
    sh = b".anim\0\0\0" + struct.pack("<IIIIIIHHI", len(blob), new_rva, raw_size, raw_off, 0, 0, 0, 0, 0xE0000060)
    d[hdr_end:hdr_end + 40] = sh
    struct.pack_into("<H", d, pe + 6, nsec + 1)
    struct.pack_into("<I", d, opt + 56, align(new_rva + len(blob), sec_align))
    struct.pack_into("<I", d, opt + 16, va_entry_stub - base)               # entry point baru
    struct.pack_into("<I", d, opt + 64, 0)                                  # checksum

    # 5. Patch situs hook PreDraw
    o = va2off(HOOK_VA)
    d[o:o + 5] = b"\xE9" + struct.pack("<i", va_cave - (HOOK_VA + 5))
    # 6. Arahkan semua call GetImage ke cave LoadImage
    for off, va in sites:
        d[off + 1:off + 5] = struct.pack("<i", va_cave2 - (va + 5))
    print(f"[OK] section .anim @0x{new_va:08x}, entry stub 0x{va_entry_stub:08x}, "
          f"cave PreDraw 0x{va_cave:08x}, cave LoadImage 0x{va_cave2:08x}")

    open(dst, "wb").write(d)
    print(f"[DONE] -> {dst}")

if __name__ == "__main__":
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
