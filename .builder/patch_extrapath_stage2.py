"""patch_extrapath_stage2.py - TAHAP 2: aktifkan path ke-4..ke-10 di Zuma.exe (setelah Tahap 1).

Pemakaian: python patch_extrapath_stage2.py <Zuma_in.exe> <Zuma_out.exe>
Input WAJIB sudah dipatch Tahap 1 (patch_extrapath.py). Butuh: pip install capstone.

Perubahan:
  A. 2x 'push 0x220' (alokasi LevelDesc di ctor Board) -> 'push 0x588'   (3 record asli + 7 ekstra + counter @+0x584)
  B. 2x 'call 0x417640' (ctor LevelDesc) -> cave: panggil ctor asli lalu nol-kan [0x220..0x588)
  C. 'cmp ecx,0x174' di FUN_00418C40 -> 'cmp ecx,0x4D8'  (batas loop staging: 10 record)
  D. 0x418CE8 -> cave: panggil ZEP_BindExtras(Board*, LevelDesc* staging) dari zumaextrapath.dll
  E. 0x4055FE (swap) -> cave: count = 404cf0() + [LevelDesc_aktif+0x584]
  F. HoleMgr (FUN_00402790/00402810/00402860): guard di awal fungsi -> kalau curve idx >= 3, langsung ret.
     (array mapping +0x78 hanya 3 slot & array record hanya muat 3 lubang dalam alokasi 300 byte)
Semua byte divalidasi dulu; satu saja tidak cocok -> ABORT, tidak ada yang ditulis.
"""
import struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_32, CS_GRP_JUMP, CS_GRP_CALL, CS_GRP_RET, CS_GRP_BRANCH_RELATIVE

LEVELDESC_CTOR = 0x00417640
ALLOC_SITES    = (0x00418BB9, 0x00418BE6)                 # push imm32
OLD_ALLOC, NEW_ALLOC = 0x220, 0x588
EXTRA_CNT_OFF  = 0x584
CMP_VA, CMP_EXPECT = 0x00418D1D, bytes.fromhex("81F974010000")
BIND_VA, BIND_EXPECT = 0x00418CE8, bytes.fromhex("33C9894DEC")
BIND_STAGE1_VA, BIND_STAGE1_EXPECT = 0x00418CED, bytes.fromhex("8B7E6C")   # hasil Tahap 1
SWAP_VA, SWAP_EXPECT = 0x004055FE, bytes.fromhex("E8EDF6FFFF")
COUNT_FN = 0x00404CF0
HOLE_FUNCS = {0x00402790: 0x08, 0x00402810: 0x08, 0x00402860: 0x10}        # VA -> byte argumen (ret N)
HOLE_MIN_CURVE = 3

def align(v, a): return (v + a - 1) // a * a

def main(src, dst):
    d = bytearray(open(src, "rb").read())
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    assert d[pe:pe+4] == b"PE\0\0", "bukan PE"
    nsec, = struct.unpack_from("<H", d, pe + 6)
    optsz, = struct.unpack_from("<H", d, pe + 20)
    opt = pe + 24
    assert struct.unpack_from("<H", d, opt)[0] == 0x10B, "bukan PE32"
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
        chars, = struct.unpack_from("<I", d, o + 36)
        secs.append((name, vaddr, vsize, rsize, roff, chars))
    if not any(s[0] == b".zep" for s in secs):
        sys.exit("[ABORT] section .zep tidak ada - jalankan Tahap 1 dulu.")
    if any(s[0] == b".zep2" for s in secs):
        sys.exit("[ABORT] Tahap 2 sudah terpasang. Mulai dari exe hasil Tahap 1.")

    def rva2off(rva):
        for _, vaddr, vsize, rsize, roff, _c in secs:
            if vaddr <= rva < vaddr + max(vsize, rsize): return roff + rva - vaddr
        raise ValueError(f"RVA 0x{rva:x} di luar section")
    def va2off(va): return rva2off(va - base)
    def rd(va, n): o = va2off(va); return bytes(d[o:o+n])
    def wr(va, data): o = va2off(va); d[o:o+len(data)] = data

    md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True
    def steal(va, need=5):
        out, n = b"", 0
        for ins in md.disasm(rd(va, 32), va):
            if ins.group(CS_GRP_JUMP) or ins.group(CS_GRP_CALL) or ins.group(CS_GRP_RET) or ins.group(CS_GRP_BRANCH_RELATIVE):
                sys.exit(f"[ABORT] instruksi relatif/cabang di prolog 0x{va:08X}: {ins.mnemonic} {ins.op_str} - tidak bisa direlokasi otomatis")
            out += bytes(ins.bytes); n += ins.size
            if n >= need: return out, n
        sys.exit(f"[ABORT] gagal membaca prolog 0x{va:08X}")

    # ---- 1. validasi
    bad = []
    def check(va, expect, what):
        got = rd(va, len(expect))
        if got != expect: bad.append(f"  {what} @0x{va:08X}: ada {got.hex(' ')} | harapan {expect.hex(' ')}")
    for va in ALLOC_SITES: check(va, b"\x68" + struct.pack("<I", OLD_ALLOC), "push 0x220")
    check(CMP_VA, CMP_EXPECT, "cmp ecx,0x174")
    check(BIND_VA, BIND_EXPECT, "situs BindExtras")
    check(BIND_STAGE1_VA, BIND_STAGE1_EXPECT, "loop staging hasil Tahap 1")
    check(SWAP_VA, SWAP_EXPECT, "call count di swap")
    if bad: sys.exit("[ABORT] byte tidak cocok, tidak ada yang ditulis:\n" + "\n".join(bad))
    # call ke ctor LevelDesc
    ctor_calls = []
    for name, vaddr, vsize, rsize, roff, chars in secs:
        if not (chars & 0x20) or name in (b".zep",): continue
        seg = bytes(d[roff:roff + min(vsize or rsize, rsize)]); i = seg.find(b"\xE8")
        while i != -1:
            if i + 5 <= len(seg):
                rel, = struct.unpack_from("<i", seg, i + 1); va = base + vaddr + i
                if ((va + 5 + rel) & 0xFFFFFFFF) == LEVELDESC_CTOR: ctor_calls.append(va)
            i = seg.find(b"\xE8", i + 1)
    near = [v for v in ctor_calls if 0x00418B00 <= v < 0x00418C40]
    if len(near) != 2: sys.exit(f"[ABORT] diharapkan 2 call ctor LevelDesc di Board::Board, ketemu {[hex(v) for v in near]} (semua: {[hex(v) for v in ctor_calls]})")
    for v in near:
        if rd(v - 2, 2) != b"\x8B\xC8": sys.exit(f"[ABORT] sebelum call 0x{v:08X} bukan 'mov ecx,eax' (ada {rd(v-2,2).hex()}); asumsi __fastcall perlu dicek")
    hole_steal = {va: steal(va) for va in HOLE_FUNCS}
    print("[OK] semua situs tervalidasi")

    # ---- 2. IAT
    iat = {}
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
                    o = rva2off(ent) + 2; nm = bytes(d[o:d.index(b"\0", o)])
                    if nm in (b"LoadLibraryA", b"GetProcAddress"): iat[nm] = base + ft + 4 * i
                i += 1
        p += 20
    for n in (b"LoadLibraryA", b"GetProcAddress"):
        if n not in iat: sys.exit(f"[ABORT] {n.decode()} tidak ada di IAT")

    # ---- 3. susun section .zep2
    last = max(secs, key=lambda s: s[1])
    new_rva = align(last[1] + max(last[2], last[3]), sec_align); new_va = base + new_rva
    blob = bytearray()
    def here(): return new_va + len(blob)
    def pad():
        while len(blob) % 16: blob.append(0xCC)
    class Asm:
        def __init__(s): s.b = bytearray(); s.start = here()
        def va(s): return s.start + len(s.b)
        def raw(s, x): s.b += x
        def call(s, t): s.b += b"\xE8" + struct.pack("<i", t - (s.va() + 5))
        def jmp(s, t): s.b += b"\xE9" + struct.pack("<i", t - (s.va() + 5))
    def emit(a): 
        assert a.start == new_va + len(blob); blob.extend(a.b); pad()

    va_ptr_bind = here(); blob += b"\0\0\0\0"
    va_ptr_addhole = here(); blob += b"\0\0\0\0"
    va_ptr_setpct = here(); blob += b"\0\0\0\0"
    va_ptr_setsomething = here(); blob += b"\0\0\0\0"

    va_dll = here(); blob += b"zumaextrapath.dll\0"
    va_fn_bind = here(); blob += b"ZEP_BindExtras\0"
    va_fn_addhole = here(); blob += b"ZEP_AddHole\0"
    va_fn_setpct = here(); blob += b"ZEP_SetHolePercent\0"
    va_fn_setsomething = here(); blob += b"ZEP_SetHoleSomething\0"; pad()

    a = Asm(); va_stub = a.start                       # entry stub baru -> entry lama (stub Tahap 1)
    a.raw(b"\x60\x9C" + b"\x68" + struct.pack("<I", va_dll) + b"\xFF\x15" + struct.pack("<I", iat[b"LoadLibraryA"]))
    a.raw(b"\x85\xC0"); jz = len(a.b); a.raw(b"\x74\x00")
    a.raw(b"\x89\xC6")                                 # mov esi, eax (esi = hDll)
    for fn_va, ptr_va in [(va_fn_bind, va_ptr_bind),
                          (va_fn_addhole, va_ptr_addhole),
                          (va_fn_setpct, va_ptr_setpct),
                          (va_fn_setsomething, va_ptr_setsomething)]:
        a.raw(b"\x68" + struct.pack("<I", fn_va) + b"\x56\xFF\x15" + struct.pack("<I", iat[b"GetProcAddress"]))
        a.raw(b"\xA3" + struct.pack("<I", ptr_va))     # mov [ptr_va], eax
    a.b[jz+1] = len(a.b) - (jz+2)
    a.raw(b"\x9D\x61"); a.jmp(base + entry_rva); emit(a)

    a = Asm(); va_zero = a.start                       # pengganti 'call ctor LevelDesc' (fastcall, ecx=this)
    a.call(LEVELDESC_CTOR); a.raw(b"\x85\xC0"); jz = len(a.b); a.raw(b"\x74\x00")
    a.raw(b"\x57\x51\x50" + b"\x8D\xB8" + struct.pack("<I", OLD_ALLOC))          # push edi,ecx,eax ; lea edi,[eax+0x220]
    a.raw(b"\xB9" + struct.pack("<I", (NEW_ALLOC - OLD_ALLOC) // 4) + b"\x31\xC0\xF3\xAB")   # mov ecx,n ; xor eax,eax ; rep stosd
    a.raw(b"\x58\x59\x5F"); a.b[jz+1] = len(a.b) - (jz+2); a.raw(b"\xC3"); emit(a)

    a = Asm(); va_bind = a.start                       # D
    a.raw(b"\x60\x9C\xA1" + struct.pack("<I", va_ptr_bind) + b"\x85\xC0"); jz = len(a.b); a.raw(b"\x74\x00")
    a.raw(b"\xFF\xB6\xFC\x00\x00\x00\x56\xFF\xD0\x83\xC4\x08"); a.b[jz+1] = len(a.b) - (jz+2)
    a.raw(b"\x9D\x61\x33\xC9\x89\x4D\xEC"); a.jmp(BIND_VA + 5); emit(a)

    a = Asm(); va_swap = a.start                       # E
    a.raw(b"\x51"); a.call(COUNT_FN)
    a.raw(b"\x59\x0F\xB6\xC0\x03\x81" + struct.pack("<I", EXTRA_CNT_OFF) + b"\xC3"); emit(a)

    HOLE_DISPATCH = {
        0x00402860: (0x10, va_ptr_addhole),
        0x00402790: (0x08, va_ptr_setpct),
        0x00402810: (0x08, va_ptr_setsomething)
    }

    va_hole = {}
    for va, (nargs, slot_ptr) in HOLE_DISPATCH.items(): # F
        stolen, n = hole_steal[va]
        a = Asm(); va_hole[va] = (a.start, n)
        # cmp dword ptr [esp+4], 3
        a.raw(b"\x83\x7C\x24\x04" + bytes([HOLE_MIN_CURVE]))
        jl_off_idx = len(a.b); a.raw(b"\x7C\x00")             # jl original
        # cmp dword ptr [slot_ptr], 0
        a.raw(b"\x83\x3D" + struct.pack("<I", slot_ptr) + b"\x00")
        je_off_idx = len(a.b); a.raw(b"\x74\x00")             # je do_ret
        # jmp dword ptr [slot_ptr]
        a.raw(b"\xFF\x25" + struct.pack("<I", slot_ptr))
        # do_ret:
        a.b[je_off_idx+1] = len(a.b) - (je_off_idx+2)
        a.raw(b"\xC2" + struct.pack("<H", nargs))            # ret nargs
        # original:
        a.b[jl_off_idx+1] = len(a.b) - (jl_off_idx+2)
        a.raw(stolen)
        a.jmp(va + n)
        emit(a)

    # ---- 4. tulis section + header
    hdr_end = sec_tab + nsec * 40
    first_raw = min(s_[4] for s_ in secs if s_[4])
    assert hdr_end + 40 <= first_raw and not any(d[hdr_end:hdr_end+40]), "tidak ada ruang header section"
    raw_off = align(len(d), file_align); d += b"\0" * (raw_off - len(d))
    raw_size = align(len(blob), file_align); d += bytes(blob) + b"\0" * (raw_size - len(blob))
    d[hdr_end:hdr_end+40] = b".zep2\0\0\0" + struct.pack("<IIIIIIHHI", len(blob), new_rva, raw_size, raw_off, 0, 0, 0, 0, 0xE0000060)
    struct.pack_into("<H", d, pe + 6, nsec + 1)
    struct.pack_into("<I", d, opt + 56, align(new_rva + len(blob), sec_align))
    struct.pack_into("<I", d, opt + 16, va_stub - base)
    struct.pack_into("<I", d, opt + 64, 0)

    # ---- 5. patch kode
    for va in ALLOC_SITES: wr(va + 1, struct.pack("<I", NEW_ALLOC))
    for v in near: wr(v + 1, struct.pack("<i", va_zero - (v + 5)))
    wr(CMP_VA + 2, struct.pack("<I", 10 * 0x7C))
    wr(BIND_VA, b"\xE9" + struct.pack("<i", va_bind - (BIND_VA + 5)))
    wr(SWAP_VA + 1, struct.pack("<i", va_swap - (SWAP_VA + 5)))
    for va, (cave, n) in va_hole.items():
        wr(va, b"\xE9" + struct.pack("<i", cave - (va + 5)) + b"\x90" * (n - 5))
    open(dst, "wb").write(d)
    print(f"[DONE] Tahap 2 terpasang -> {dst}  (.zep2 @0x{new_va:08X}, entry stub 0x{va_stub:08X})")

if __name__ == "__main__":
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
