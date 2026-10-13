"""patch_extrapath.py - TAHAP 1 dari dukungan path ke-4..ke-10 untuk Zuma Deluxe.

Pemakaian: python patch_extrapath.py <Zuma_in.exe> <Zuma_out.exe>
(Input: Zuma.exe vanilla ATAU hasil build_mod_exe.py / patch_anim_hook.py. in dan out boleh sama.)

TAHAP 1 TIDAK menambah path baru. Tujuannya: memindahkan array pointer Curve milik Board
(yang aslinya hanya muat 3 + 3 staging) ke array heap berkapasitas 10, TANPA mengubah perilaku game.
Kalau Tahap 1 benar, game harus main PERSIS seperti sebelum patch ini.

Desain ("array basis + cermin"):
  Board+0x68  -> pointer ke array AKTIF   (10 slot)      [dulu: Curve staging[0]]
  Board+0x6c  -> pointer ke array STAGING (10 slot)      [dulu: Curve staging[1]]
  Board+0x5c/0x60/0x64 tetap berisi Curve aktif [0..2]   (cermin; kode yang membaca langsung tetap benar)
  Setiap loop 'lea reg,[Board+0x5c]' diubah jadi 'mov reg,[Board+0x68]' (sama panjang, 1 instruksi)
  Setiap loop staging 'lea reg,[Board+0x68]' diubah jadi 'mov reg,[Board+0x6c]'

Perubahan:
  A. 19 situs loop aktif  : lea/add reg,..0x5c  ->  mov reg,[base+0x68]
  B. 3 situs loop staging : lea reg,[esi+0x68]  ->  mov reg,[esi+0x6c]
  C. Destruktor Board     : lewati penghapusan staging (pointer-nya kini pointer array)
  D. FUN_00405590 (swap)  : tulis ulang bagian swap Curve: tukar basis array + muat ulang cermin
  E. Konstruktor Board    : cave di 0x418AF1 mengalokasikan 2 array dan mengisi slot 0..2
  F. Loader               : entry point -> LoadLibraryA("zumaextrapath.dll") (opsional, hanya untuk log crash)

Semua byte divalidasi dulu. Jika ada satu saja yang beda, patch dibatalkan dan file TIDAK ditulis.
"""
import struct, sys

# ----------------------------------------------------------------------------- tabel situs
OPNEW_VA   = 0x004D1915     # operator new(size), cdecl
CTOR_HOOK  = 0x00418AF1     # 'push 0x12c' tepat sesudah loop pembuat 6 Curve di ctor Board
CTOR_BACK  = CTOR_HOOK + 5
CTOR_EXPECT = bytes.fromhex("682C010000")

SWAP_VA    = 0x004055B0     # awal bagian swap Curve di FUN_00405590 .. 0x4055F7
SWAP_LEN   = 0x48
SWAP_NEXT  = bytes.fromhex("8B8EF8000000" "E8EDF6FFFF")  # mov ecx,[esi+0xf8] ; call 0x404cf0 (tepat setelah region)
SWAP_NEXT_VA = 0x004055F8
# Isi asli region swap (divalidasi byte demi byte)
SWAP_EXPECT = bytes.fromhex(
    "8B5668" "8B465C" "89565C" "894668"          # swap [5c]<->[68]
    "8B4E78" "8B4674" "894E74" "894678"          # swap [74]<->[78]
    "8B566C" "8B4660" "895660" "89466C"          # swap [60]<->[6c]
    "8B4E78" "8B4674" "894E74" "894678"
    "8B5670" "8B4664" "895664" "894670"          # swap [64]<->[70]
    "8B4E78" "8B4674" "894E74" "894678")
assert len(SWAP_EXPECT) == SWAP_LEN
SWAP_NEW = bytes.fromhex(
    "8B566C" "8B4668" "895668" "89466C"          # tukar basis aktif<->staging
    "8B4E78" "8B4674" "894E74" "894678"          # tukar [74]<->[78] (tiga swap asli = satu swap)
    "8B4668"                                     # mov eax,[esi+0x68]  (basis aktif baru)
    "8B08" "894E5C"                              # [5c] = A[0]
    "8B4804" "894E60"                            # [60] = A[1]
    "8B4808" "894E64")                           # [64] = A[2]
SWAP_NEW += b"\x90" * (SWAP_LEN - len(SWAP_NEW))

# Situs loop AKTIF: (va, byte asli, byte baru)
#   lea reg,[base+0x5c]  = 8D mm 5C   ->  mov reg,[base+0x68] = 8B mm 68
#   add ebx,0x5c         = 83 C3 5C   ->  mov ebx,[ebx+0x68]  = 8B 5B 68
ACTIVE = {
    0x00408016: "8D565C", 0x0040918D: "8D5E5C", 0x004091C4: "8D7E5C", 0x004093A1: "8D5E5C",
    0x00413D17: "8D4E5C", 0x00416B90: "8D565C", 0x004173A5: "8D5E5C", 0x0041A7C2: "8D465C",
    0x0041C710: "8D465C", 0x0041C747: "8D465C", 0x004214A6: "8D5E5C", 0x0042173B: "8D7E5C",
    0x004218A3: "8D5E5C", 0x00421966: "8D7B5C", 0x0042199F: "83C35C", 0x004219D0: "8D4B5C",
    0x00421A89: "8D565C", 0x00421B49: "8D7E5C", 0x00421C91: "8D5E5C",
}
# Situs loop STAGING: lea reg,[esi+0x68] -> mov reg,[esi+0x6c]
STAGING = {0x00418CED: "8D7E68", 0x00418D40: "8D4668", 0x00418D90: "8D5E68"}
# Destruktor Board: mov ecx,[edi] (staging) -> xor ecx,ecx
DTOR_VA, DTOR_EXPECT, DTOR_NEW = 0x00419EDD, "8B0F", "33C9"

# 4 situs loop transisi / efek yang memakai offset variabel immediate 0x5c:
# Validasi byte-per-byte ketat sebelum diubah
EXTRA_LOOPS = {
    # Situs 1 (FUN_00426260, 0x4262B0): mov ecx,[eax+0x68] ; mov ecx,[ecx+ebx*4]
    0x004262B0: (bytes.fromhex("8B4D088B0C01"), bytes.fromhex("8B48688B0C99"), "Situs 1 (0x4262B0) loop curve"),
    # Situs 2 (FUN_00428350, 0x428390): mov edx,[esi+4] ; mov edx,[edx+0x68] ; mov ecx,[edx+ebx*4]
    0x00428390: (bytes.fromhex("8B56048B45FC8B0C10"), bytes.fromhex("8B56048B52688B0C9A"), "Situs 2 (0x428390) loop curve"),
    # Situs 3 (FUN_004288E0):
    0x00428B37: (bytes.fromhex("BB5C0000008D642400"), bytes.fromhex("8B5E048B5B68909090"), "Situs 3 (0x428B37) init ebx=A"),
    0x00428B40: (bytes.fromhex("8B4E048B0C0B"), bytes.fromhex("8B0CBB909090"), "Situs 3 (0x428B40) loop curve 1"),
    0x00428B4B: (bytes.fromhex("8B56048B0C13"), bytes.fromhex("8B0CBB909090"), "Situs 3 (0x428B4B) loop curve 2"),
    0x00428B67: (bytes.fromhex("83C304"), bytes.fromhex("909090"), "Situs 3 (0x428B67) nop add ebx,4"),
    # Situs 4 (FUN_00429460):
    0x00429499: (bytes.fromhex("BF5C0000008BFF"), bytes.fromhex("8B7E048B7F6890"), "Situs 4 (0x429499) init edi=A"),
    0x004294A0: (bytes.fromhex("83FF5C"), bytes.fromhex("83FB00"), "Situs 4 (0x4294A0) cmp ebx, 0"),
    0x004294AC: (bytes.fromhex("8B5604518B0C3A"), bytes.fromhex("518B0C9F909090"), "Situs 4 (0x4294AC) loop curve"),
    0x004294C5: (bytes.fromhex("83C704"), bytes.fromhex("909090"), "Situs 4 (0x4294C5) nop add edi,4"),
}

# Patch alokasi dan konstruksi HoleMgr (kapasitas 10 hole, ukuran total 0x308):
HOLEMGR_PATCHES = {
    # Alokasi 2 staging HoleMgr di Board::Board (0x00418B15): push 0x12c -> push 0x308
    0x00418B15: (bytes.fromhex("682C010000"), bytes.fromhex("6808030000"), "HoleMgr staging alloc (push 0x308)"),
    # HoleMgr ctor (0x0040DED7): push 3 -> push 10 untuk __ehvec_ctor (10 slot Hole)
    0x0040DED7: (bytes.fromhex("6A03"), bytes.fromhex("6A0A"), "HoleMgr ctor __ehvec_ctor (push 10)"),
    # HoleMgr dtor (0x0040DFB1): push 3 -> push 10 untuk __ehvec_dtor (10 slot Hole)
    0x0040DFB1: (bytes.fromhex("6A03"), bytes.fromhex("6A0A"), "HoleMgr dtor __ehvec_dtor (push 10)"),
}

def active_new(orig):
    b = bytearray.fromhex(orig)
    if b[0] == 0x8D:           # lea reg,[base+5c]
        return bytes([0x8B, b[1], 0x68])
    if b[0] == 0x83 and b[1] == 0xC3:   # add ebx,5c  -> mov ebx,[ebx+68]
        return bytes([0x8B, 0x5B, 0x68])
    raise ValueError(orig)

def staging_new(orig):
    b = bytearray.fromhex(orig)
    return bytes([0x8B, b[1], 0x6C])

def align(v, a): return (v + a - 1) // a * a

def build_ctor_cave(va, back_va):
    c = bytearray()
    def call(target):
        c.extend(b"\xE8"); c.extend(struct.pack("<i", target - (va + len(c) + 4)))
    c += b"\x60"                                   # pushad
    c += b"\x6A\x28"; call(OPNEW_VA); c += b"\x83\xC4\x04"   # A = new(40)
    c += b"\x89\xC7"                               # mov edi,eax
    c += b"\x6A\x28"; call(OPNEW_VA); c += b"\x83\xC4\x04"   # S = new(40)
    c += b"\x89\xC3"                               # mov ebx,eax
    c += b"\x31\xC0"                               # xor eax,eax
    for d in range(0x0C, 0x28, 4): c += b"\x89\x47" + bytes([d])   # A[3..9] = 0
    for d in range(0x0C, 0x28, 4): c += b"\x89\x43" + bytes([d])   # S[3..9] = 0
    c += b"\x8B\x46\x5C\x89\x07"                   # A[0] = [esi+5c]
    c += b"\x8B\x46\x60\x89\x47\x04"               # A[1] = [esi+60]
    c += b"\x8B\x46\x64\x89\x47\x08"               # A[2] = [esi+64]
    c += b"\x8B\x46\x68\x89\x03"                   # S[0] = [esi+68]
    c += b"\x8B\x46\x6C\x89\x43\x04"               # S[1] = [esi+6c]
    c += b"\x8B\x46\x70\x89\x43\x08"               # S[2] = [esi+70]
    c += b"\x89\x7E\x68"                           # [esi+68] = A
    c += b"\x89\x5E\x6C"                           # [esi+6c] = S
    c += b"\x61"                                   # popad
    c += b"\x68\x08\x03\x00\x00"                   # push 0x308 (alokasi HoleMgr aktif)
    c += b"\xE9" + struct.pack("<i", back_va - (va + len(c) + 5))
    return bytes(c)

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
    imp_rva, _ = struct.unpack_from("<II", d, opt + 96 + 8)
    sec_tab = opt + optsz

    secs = []
    for i in range(nsec):
        o = sec_tab + i * 40
        name = bytes(d[o:o+8]).rstrip(b"\0")
        vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", d, o + 8)
        secs.append((name, vaddr, vsize, rsize, roff))
    if any(s[0] == b".zep" for s in secs):
        sys.exit("[ABORT] section .zep sudah ada - exe ini sudah dipatch. Mulai dari Zuma.exe yang belum dipatch Tahap 1.")

    def rva2off(rva):
        for _, vaddr, vsize, rsize, roff in secs:
            if vaddr <= rva < vaddr + max(vsize, rsize):
                return roff + rva - vaddr
        raise ValueError(f"RVA 0x{rva:x} di luar section")
    def va2off(va): return rva2off(va - base)
    def rd(va, n): o = va2off(va); return bytes(d[o:o+n])

    # ---- 1. validasi SEMUA situs sebelum menulis apa pun
    bad = []
    def check(va, expect, what):
        got = rd(va, len(expect))
        if got != expect: bad.append(f"  {what} @0x{va:08X}: ada {got.hex(' ')} | harapan {expect.hex(' ')}")
    for va, orig in ACTIVE.items():  check(va, bytes.fromhex(orig), "loop aktif")
    for va, orig in STAGING.items(): check(va, bytes.fromhex(orig), "loop staging")
    for va, (orig, _new, what) in EXTRA_LOOPS.items(): check(va, orig, what)
    for va, (orig, _new, what) in HOLEMGR_PATCHES.items(): check(va, orig, what)
    check(DTOR_VA, bytes.fromhex(DTOR_EXPECT), "destruktor Board")
    check(CTOR_HOOK, CTOR_EXPECT, "ctor Board")
    check(SWAP_VA, SWAP_EXPECT, "swap Curve")
    check(SWAP_NEXT_VA, SWAP_NEXT, "setelah swap")
    check(OPNEW_VA, bytes.fromhex("568B742408"), "operator new")   # push esi; mov esi,[esp+8]
    if bad:
        sys.exit("[ABORT] byte tidak cocok - ini bukan Zuma.exe 1.0.0.1 yang diharapkan, tidak ada yang ditulis:\n" + "\n".join(bad))
    print(f"[OK] semua situs tervalidasi: {len(ACTIVE)} loop aktif, {len(STAGING)} loop staging, {len(EXTRA_LOOPS)} situs loop immediate (4 fungsi), dtor, ctor, swap")

    # ---- 2. cari IAT LoadLibraryA
    iat_ll = None
    p = rva2off(imp_rva)
    while True:
        oft, _, _, name_rva, ft = struct.unpack_from("<IIIII", d, p)
        if name_rva == 0 and ft == 0: break
        if d[rva2off(name_rva):rva2off(name_rva)+13].lower().startswith(b"kernel32.dll"):
            thunk = oft or ft; i = 0
            while True:
                ent, = struct.unpack_from("<I", d, rva2off(thunk) + 4 * i)
                if ent == 0: break
                if not ent & 0x80000000:
                    o = rva2off(ent) + 2
                    if bytes(d[o:d.index(b"\0", o)]) == b"LoadLibraryA": iat_ll = base + ft + 4 * i
                i += 1
        p += 20
    if iat_ll is None: sys.exit("[ABORT] LoadLibraryA tidak ada di import table")
    print(f"[OK] IAT LoadLibraryA=0x{iat_ll:08X}")

    # ---- 3. isi section .zep : [string][entry stub][ctor cave]
    last = max(secs, key=lambda s: s[1])
    new_rva = align(last[1] + max(last[2], last[3]), sec_align)
    new_va = base + new_rva
    blob = bytearray()
    va_dll = new_va + len(blob); blob += b"zumaextrapath.dll\0"
    while len(blob) % 16: blob += b"\xCC"

    va_stub = new_va + len(blob)
    s = bytearray()
    s += b"\x60\x9C"                                                  # pushad; pushfd
    s += b"\x68" + struct.pack("<I", va_dll)                          # push "zumaextrapath.dll"
    s += b"\xFF\x15" + struct.pack("<I", iat_ll)                      # call [LoadLibraryA]  (hasil diabaikan)
    s += b"\x9D\x61"                                                  # popfd; popad
    orig_entry = base + entry_rva
    s += b"\xE9" + struct.pack("<i", orig_entry - (va_stub + len(s) + 5))
    blob += s
    while len(blob) % 16: blob += b"\xCC"

    va_cave = new_va + len(blob)
    blob += build_ctor_cave(va_cave, CTOR_BACK)

    # ---- 4. tulis section baru
    hdr_end = sec_tab + nsec * 40
    first_raw = min(s_[4] for s_ in secs if s_[4])
    assert hdr_end + 40 <= first_raw and not any(d[hdr_end:hdr_end + 40]), "tidak ada ruang untuk section header baru"
    raw_off = align(len(d), file_align)
    d += b"\0" * (raw_off - len(d))
    raw_size = align(len(blob), file_align)
    d += bytes(blob) + b"\0" * (raw_size - len(blob))
    sh = b".zep\0\0\0\0" + struct.pack("<IIIIIIHHI", len(blob), new_rva, raw_size, raw_off, 0, 0, 0, 0, 0xE0000060)
    d[hdr_end:hdr_end + 40] = sh
    struct.pack_into("<H", d, pe + 6, nsec + 1)
    struct.pack_into("<I", d, opt + 56, align(new_rva + len(blob), sec_align))   # SizeOfImage
    struct.pack_into("<I", d, opt + 16, va_stub - base)                          # entry point baru
    struct.pack_into("<I", d, opt + 64, 0)                                       # checksum

    # ---- 5. terapkan patch kode (offset file dihitung dari section ASLI)
    def wr(va, data):
        o = va2off(va); d[o:o+len(data)] = data
    for va, orig in ACTIVE.items():  wr(va, active_new(orig))
    for va, orig in STAGING.items(): wr(va, staging_new(orig))
    for va, (_orig, new, _what) in EXTRA_LOOPS.items(): wr(va, new)
    for va, (_orig, new, _what) in HOLEMGR_PATCHES.items(): wr(va, new)
    wr(DTOR_VA, bytes.fromhex(DTOR_NEW))
    wr(SWAP_VA, SWAP_NEW)
    wr(CTOR_HOOK, b"\xE9" + struct.pack("<i", va_cave - (CTOR_HOOK + 5)))

    print(f"[OK] section .zep @0x{new_va:08X}  loader stub 0x{va_stub:08X}  ctor cave 0x{va_cave:08X}")
    open(dst, "wb").write(d)
    print(f"[DONE] Tahap 1 terpasang -> {dst}")

if __name__ == "__main__":
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
