"""patch_extrapath_stage2.py - STAGE 2: Activate 4th..10th curve paths in Zuma.exe (following Stage 1).

Usage: python patch_extrapath_stage2.py <Zuma_in.exe> <Zuma_out.exe>
Input MUST already be patched with Stage 1 (patch_extrapath.py). Requires: pip install capstone.

Modifications:
  A. 2x 'push 0x220' (LevelDesc allocation in Board ctor) -> 'push 0x588'
  B. 2x 'call 0x417640' (LevelDesc ctor) -> cave: calls original ctor, then zeroes [0x220..0x588)
  C. 'cmp ecx,0x174' in FUN_00418C40 -> 'cmp ecx,0x4D8' (staging loop bound: 10 records)
  D. 0x418CE8 -> cave: calls ZEP_BindExtras(Board*, LevelDesc* staging) from zumaextrapath.dll
  E. 0x4055FE (swap) -> cave: count = 404cf0() + [active_LevelDesc+0x584]
  F. HoleMgr (FUN_00402790/00402810/00402860): entry guard -> dispatch via zumaextrapath.dll IAT

Section .zep2 is PURE RX CODE (characteristics 0x60000020: CODE | EXECUTE | READ).
No entry point stubs, no entry point hijacking.
"""

import sys
import os
import struct
import hashlib

sys.path.append(os.path.dirname(__file__))
from pe_util import PEFile, align

LEVELDESC_CTOR = 0x00417640
ALLOC_SITES    = (0x00418BB9, 0x00418BE6)                 # push imm32
OLD_ALLOC, NEW_ALLOC = 0x220, 0x588
EXTRA_CNT_OFF  = 0x584
CMP_VA, CMP_EXPECT = 0x00418D1D, bytes.fromhex("81F974010000")
BIND_VA, BIND_EXPECT = 0x00418CE8, bytes.fromhex("33C9894DEC")
BIND_STAGE1_VA, BIND_STAGE1_EXPECT = 0x00418CED, bytes.fromhex("8B7E6C")   # Stage 1 result
SWAP_VA, SWAP_EXPECT = 0x004055FE, bytes.fromhex("E8EDF6FFFF")
COUNT_FN = 0x00404CF0
HOLE_FUNCS = {0x00402790: 0x08, 0x00402810: 0x08, 0x00402860: 0x10}        # VA -> argument bytes (ret N)
HOLE_MIN_CURVE = 3

# Verified deterministic hole prologue metrics for Zuma Deluxe retail v1.0.0.1:
# VA: (prologue_len, sha256_of_stolen_bytes)
# Raw instructions are read dynamically from user's retail binary at runtime.
HOLE_PROLOGUES = {
    0x00402790: (6, "752d295d4b35e84bb368c9514d4c5fc8dd12e5ea23bbc5bf50c4d518aca7d346"),
    0x00402810: (6, "65c8e94615d9debf237b1fd8eea43f7ccfbc5665a10a1c187d3cc2f48a9e9f17"),
    0x00402860: (6, "dff450abf084d622f21cd9d7f7ca9ce9627a6a5d4221f084bad43a6547be71c6")
}

ZEP2_CHARS = 0x60000020  # IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ

def patch_extrapath_stage2(src, dst):
    pe = PEFile(src)

    if not pe.find_section_by_name('.zep'):
        sys.exit("[ABORT] Section .zep not found - run Stage 1 first.")
    if pe.find_section_by_name('.zep2'):
        print("[INFO] Section .zep2 already present in executable.")
        if src != dst:
            pe.save(dst)
        return

    # 1. Lookup IAT slots from zumaextrapath.dll
    va_ptr_bind = pe.find_iat('zumaextrapath.dll', 'ZEP_BindExtras')
    va_ptr_addhole = pe.find_iat('zumaextrapath.dll', 'ZEP_AddHole')
    va_ptr_setpct = pe.find_iat('zumaextrapath.dll', 'ZEP_SetHolePercent')
    va_ptr_setsomething = pe.find_iat('zumaextrapath.dll', 'ZEP_SetHoleSomething')

    for name, ptr in [('ZEP_BindExtras', va_ptr_bind),
                      ('ZEP_AddHole', va_ptr_addhole),
                      ('ZEP_SetHolePercent', va_ptr_setpct),
                      ('ZEP_SetHoleSomething', va_ptr_setsomething)]:
        if not ptr:
            sys.exit(f"[ABORT] IAT slot {name} from zumaextrapath.dll not found. Run patch_imports.py first!")

    def steal(va, need=5):
        if va not in HOLE_PROLOGUES:
            sys.exit(f"[ABORT] Unregistered prologue function: 0x{va:08X}")
        n, expected_hash = HOLE_PROLOGUES[va]
        assert n >= need, f"Prologue length {n} < requested {need}"
        off = pe.va_to_offset(va)
        if off is None:
            sys.exit(f"[ABORT] VA 0x{va:08X} outside PE bounds")
        stolen = bytes(pe.data[off:off + n])
        calc_hash = hashlib.sha256(stolen).hexdigest()
        if calc_hash != expected_hash:
            sys.exit(f"[ABORT] Prologue byte verification failed for 0x{va:08X}! Expected SHA-256 {expected_hash}, got {calc_hash}. Ensure retail Zuma.exe v1.0.0.1 is used.")

        # Optional Dev Verification if capstone is installed in local dev environment
        try:
            from capstone import Cs, CS_ARCH_X86, CS_MODE_32
            md = Cs(CS_ARCH_X86, CS_MODE_32)
            disasm_len = sum(ins.size for ins in md.disasm(stolen, va))
            if disasm_len != n:
                sys.exit(f"[ABORT] Capstone dev check failed: disassembled {disasm_len} != expected {n}")
        except ImportError:
            pass

        return stolen, n

    # 2. Validate sites
    bad = []
    def check(va, expect, what):
        off = pe.va_to_offset(va)
        if off is None:
            bad.append(f"  {what} @0x{va:08X}: outside PE")
            return
        got = bytes(pe.data[off:off + len(expect)])
        if got != expect:
            bad.append(f"  {what} @0x{va:08X}: got {got.hex(' ')} | expected {expect.hex(' ')}")

    for va in ALLOC_SITES: check(va, b"\x68" + struct.pack("<I", OLD_ALLOC), "push 0x220")
    check(CMP_VA, CMP_EXPECT, "cmp ecx,0x174")
    check(BIND_VA, BIND_EXPECT, "BindExtras site")
    check(BIND_STAGE1_VA, BIND_STAGE1_EXPECT, "Stage 1 staging loop")
    check(SWAP_VA, SWAP_EXPECT, "call count in swap")
    if bad:
        sys.exit("[ABORT] Byte mismatch, nothing written:\n" + "\n".join(bad))

    # Find LevelDesc ctor calls in Board::Board
    ctor_calls = []
    for sec in pe.sections:
        if not (sec.characteristics & 0x20) or sec.name_str in ('.zep', '.anim', '.zdata'):
            continue
        seg = bytes(pe.data[sec.raw_offset : sec.raw_offset + sec.raw_size])
        i = seg.find(b"\xE8")
        while i != -1:
            if i + 5 <= len(seg):
                rel = struct.unpack_from("<i", seg, i + 1)[0]
                va = pe.image_base + sec.virtual_address + i
                if ((va + 5 + rel) & 0xFFFFFFFF) == LEVELDESC_CTOR:
                    ctor_calls.append(va)
            i = seg.find(b"\xE8", i + 1)

    near = [v for v in ctor_calls if 0x00418B00 <= v < 0x00418C40]
    if len(near) != 2:
        sys.exit(f"[ABORT] Expected 2 LevelDesc ctor calls in Board::Board, found {[hex(v) for v in near]}")
    for v in near:
        off = pe.va_to_offset(v)
        if bytes(pe.data[off - 2 : off]) != b"\x8B\xC8":
            sys.exit(f"[ABORT] Instruction before call 0x{v:08X} is not 'mov ecx,eax'")

    hole_steal = {va: steal(va) for va in HOLE_FUNCS}
    print("[OK] All sites validated")

    # 3. Build .zep2 section content: PURE RX CODE
    last_sec = max(pe.sections, key=lambda s: s.virtual_address)
    new_rva = align(last_sec.virtual_address + max(last_sec.virtual_size, last_sec.raw_size), pe.section_alignment)
    new_va = pe.image_base + new_rva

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
        assert a.start == new_va + len(blob)
        blob.extend(a.b)
        pad()

    # Cave A: va_zero (replacement for 'call LevelDesc ctor')
    a = Asm(); va_zero = a.start
    a.call(LEVELDESC_CTOR)
    a.raw(b"\x85\xC0"); jz = len(a.b); a.raw(b"\x74\x00")
    a.raw(b"\x57\x51\x50" + b"\x8D\xB8" + struct.pack("<I", OLD_ALLOC))          # push edi,ecx,eax ; lea edi,[eax+0x220]
    a.raw(b"\xB9" + struct.pack("<I", (NEW_ALLOC - OLD_ALLOC) // 4) + b"\x31\xC0\xF3\xAB")   # mov ecx,n ; xor eax,eax ; rep stosd
    a.raw(b"\x58\x59\x5F")
    a.b[jz+1] = len(a.b) - (jz+2)
    a.raw(b"\xC3")
    emit(a)

    # Cave B: va_bind (ZEP_BindExtras)
    a = Asm(); va_bind = a.start
    a.raw(b"\x60\x9C\xA1" + struct.pack("<I", va_ptr_bind) + b"\x85\xC0"); jz = len(a.b); a.raw(b"\x74\x00")
    a.raw(b"\xFF\xB6\xFC\x00\x00\x00\x56\xFF\xD0\x83\xC4\x08")  # push [esi+0xfc], push esi, call eax, add esp, 8
    a.b[jz+1] = len(a.b) - (jz+2)
    a.raw(b"\x9D\x61\x33\xC9\x89\x4D\xEC")
    a.jmp(BIND_VA + 5)
    emit(a)

    # Cave C: va_swap (Swap Curve Count)
    a = Asm(); va_swap = a.start
    a.raw(b"\x51")  # push ecx
    a.call(COUNT_FN)
    a.raw(b"\x59\x0F\xB6\xC0\x03\x81" + struct.pack("<I", EXTRA_CNT_OFF) + b"\xC3")
    emit(a)

    # Cave D: va_hole (HoleMgr dispatches)
    HOLE_DISPATCH = {
        0x00402860: (0x10, va_ptr_addhole),
        0x00402790: (0x08, va_ptr_setpct),
        0x00402810: (0x08, va_ptr_setsomething)
    }

    va_hole = {}
    for va, (nargs, slot_ptr) in HOLE_DISPATCH.items():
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

    # 4. Add section .zep2 (0x60000020: CODE | EXECUTE | READ)
    new_sec = pe.add_section('.zep2', blob, ZEP2_CHARS)
    print(f"[OK] Section .zep2 added: RVA=0x{new_sec.virtual_address:08X}, "
          f"VSz=0x{new_sec.virtual_size:X}, Chars=0x{new_sec.characteristics:08X}")

    # 5. Apply code patches
    def wr(va, data_bytes):
        off = pe.va_to_offset(va)
        pe.data[off:off + len(data_bytes)] = data_bytes

    for va in ALLOC_SITES:
        wr(va, b"\x68" + struct.pack("<I", NEW_ALLOC))
    for v in near:
        wr(v, b"\xE8" + struct.pack("<i", va_zero - (v + 5)))

    wr(CMP_VA, bytes.fromhex("81F9D8040000"))  # cmp ecx, 0x4D8
    wr(BIND_VA, b"\xE9" + struct.pack("<i", va_bind - (BIND_VA + 5)))
    wr(SWAP_VA, b"\xE8" + struct.pack("<i", va_swap - (SWAP_VA + 5)))

    for va in HOLE_FUNCS:
        start_va, n = va_hole[va]
        wr(va, b"\xE9" + struct.pack("<i", start_va - (va + 5)) + b"\x90" * (n - 5))

    # Original vanilla entry point remains untouched!
    pe.save(dst)
    print(f"[DONE] Stage 2 applied -> {dst} (.zep2 @0x{new_sec.virtual_address + pe.image_base:08X})")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    patch_extrapath_stage2(sys.argv[1], sys.argv[2])
