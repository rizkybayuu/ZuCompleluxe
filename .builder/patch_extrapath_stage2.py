"""patch_extrapath_stage2.py - STAGE 2: Activate 4th..10th curve paths in Zuma.exe (following Stage 1).

Usage: python patch_extrapath_stage2.py <Zuma_in.exe> <Zuma_out.exe>
Input MUST already be patched with Stage 1 (patch_extrapath.py).

Clean Sidecar Architecture:
  1. LevelDesc size remains untouched at vanilla 0x220 (NO struct resizing, NO push 0x588).
  2. Swap hook at 0x004055FE sums vanilla curve count (0x404CF0) + ZEP_ExtraCount().
  3. BindExtras hook at 0x00418CE8 calls ZEP_BindExtras(Board*, LevelDesc*).
  4. CurveDesc routing hooks:
     - 0x004173F9 (FUN_004173e0): routes curves >= 3 to ZEP_GetCurveDesc
     - 0x00414564 (FUN_00414550): routes curves >= 3 to ZEP_GetCurveDesc
     - 0x004044E1 (FUN_004044d0): routes curves >= 3 to ZEP_GetCurveDesc
  5. Speed loop clamp at 0x0041A823 (FUN_0041a500): clamps iteration to min(mNumCurves, 3)
     to prevent LevelDesc overrun.
  6. HoleMgr dispatches (0x00402790, 0x00402810, 0x00402860): entry guard dispatches curves >= 3
     via zumaextrapath.dll IAT.

Section .zep2 is PURE RX CODE (characteristics 0x60000020: CODE | EXECUTE | READ).
No entry point stubs, no entry point hijacking.
"""

import sys
import os
import struct
import hashlib

sys.path.append(os.path.dirname(__file__))
from pe_util import PEFile, align

COUNT_FN    = 0x00404CF0
SWAP_VA     = 0x004055FE
SWAP_EXPECT = bytes.fromhex("E8EDF6FFFF")

BIND_VA     = 0x00418CE8
BIND_EXPECT = bytes.fromhex("33C9894DEC")

DESC_SITE1  = 0x004173F9
DESC1_EXPECT = bytes.fromhex("8D8401AC000000")

DESC_SITE2  = 0x00414564
DESC2_EXPECT = bytes.fromhex("8D9401AC000000")

DESC_SITE3  = 0x004044E1
DESC3_EXPECT = bytes.fromhex("8D9C02AC000000")

CLAMP_SITE  = 0x0041A823
CLAMP_EXPECT = bytes.fromhex("8B8E8C000000")

HOLE_FUNCS  = {0x00402790: 0x08, 0x00402810: 0x08, 0x00402860: 0x10}
HOLE_MIN_CURVE = 3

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
    va_ptr_extracount = pe.find_iat('zumaextrapath.dll', 'ZEP_ExtraCount')
    va_ptr_getdesc = pe.find_iat('zumaextrapath.dll', 'ZEP_GetCurveDesc')

    for name, ptr in [('ZEP_BindExtras', va_ptr_bind),
                      ('ZEP_AddHole', va_ptr_addhole),
                      ('ZEP_SetHolePercent', va_ptr_setpct),
                      ('ZEP_SetHoleSomething', va_ptr_setsomething),
                      ('ZEP_ExtraCount', va_ptr_extracount),
                      ('ZEP_GetCurveDesc', va_ptr_getdesc)]:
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
            sys.exit(f"[ABORT] Prologue byte verification failed for 0x{va:08X}! Expected SHA-256 {expected_hash}, got {calc_hash}.")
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

    check(SWAP_VA, SWAP_EXPECT, "Swap Curve Count Hook (FUN_00405590)")
    check(BIND_VA, BIND_EXPECT, "BindExtras site (FUN_00418c40)")
    check(DESC_SITE1, DESC1_EXPECT, "CurveDesc site 1 (FUN_004173e0)")
    check(DESC_SITE2, DESC2_EXPECT, "CurveDesc site 2 (FUN_00414550)")
    check(DESC_SITE3, DESC3_EXPECT, "CurveDesc site 3 (FUN_004044d0)")
    check(CLAMP_SITE, CLAMP_EXPECT, "Speed loop clamp site (FUN_0041a500)")

    if bad:
        sys.exit("[ABORT] Byte mismatch, nothing written:\n" + "\n".join(bad))

    hole_steal = {va: steal(va) for va in HOLE_FUNCS}
    print("[OK] All Stage 2 sites validated successfully.")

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

    # Cave A: va_swap (Swap Curve Count Hook)
    # Entry: 0x004055FE calls va_swap instead of 0x00404CF0
    a = Asm(); va_swap = a.start
    a.raw(b"\x51")                          # push ecx
    a.call(COUNT_FN)                         # call 0x404CF0 -> eax = vanilla curve count
    a.raw(b"\x59\x50")                      # pop ecx ; push eax
    a.raw(b"\xFF\x15" + struct.pack("<I", va_ptr_extracount))  # call dword ptr [va_ptr_extracount] -> eax = extra count
    a.raw(b"\x5A\x01\xD0\xC3")              # pop edx ; add eax, edx ; ret
    emit(a)

    # Cave B: va_bind (ZEP_BindExtras in FUN_00418c40)
    # Entry: 0x00418CE8 jumps to va_bind
    a = Asm(); va_bind = a.start
    a.raw(b"\x60\x9C")                      # pushad ; pushfd
    a.raw(b"\x83\x3D" + struct.pack("<I", va_ptr_bind) + b"\x00") # cmp dword ptr [va_ptr_bind], 0
    jz_bind = len(a.b); a.raw(b"\x74\x00")  # jz skip
    a.raw(b"\xFF\xB6\xFC\x00\x00\x00")      # push dword ptr [esi + 0xfc] (staging LevelDesc*)
    a.raw(b"\x56")                          # push esi (Board*)
    a.raw(b"\xFF\x15" + struct.pack("<I", va_ptr_bind)) # call dword ptr [va_ptr_bind]
    a.raw(b"\x83\xC4\x08")                  # add esp, 8
    a.b[jz_bind+1] = len(a.b) - (jz_bind+2) # skip:
    a.raw(b"\x9D\x61")                      # popfd ; popad
    a.raw(b"\x33\xC9\x89\x4D\xEC")          # xor ecx, ecx ; mov [ebp - 0x14], ecx (stolen)
    a.jmp(BIND_VA + 5)                      # jmp 0x00418CED
    emit(a)

    # Cave C: va_desc1 (CurveDesc in FUN_004173e0)
    # Replaces 'lea eax, [ecx + eax + 0xac]' (7 bytes) at 0x004173F9
    # Output: eax = CurveDesc*. Must preserve EDX (HoleMgr* in flight across hook)
    a = Asm(); va_desc1 = a.start
    a.raw(b"\x83\xFF\x03")                  # cmp edi, 3
    jl_desc1 = len(a.b); a.raw(b"\x7C\x00") # jl vanilla
    a.raw(b"\x52")                          # push edx (PRESERVE HoleMgr*)
    a.raw(b"\x57\x50")                      # push edi ; push eax
    a.raw(b"\xFF\x15" + struct.pack("<I", va_ptr_getdesc)) # call [ZEP_GetCurveDesc]
    a.raw(b"\x83\xC4\x08")                  # add esp, 8
    a.raw(b"\x5A")                          # pop edx (RESTORE HoleMgr*)
    a.raw(b"\xC3")                          # ret
    a.b[jl_desc1+1] = len(a.b) - (jl_desc1+2) # vanilla:
    a.raw(b"\x8D\x84\x01\xAC\x00\x00\x00")  # lea eax, [ecx + eax + 0xac]
    a.raw(b"\xC3")                          # ret
    emit(a)

    # Cave D: va_desc2 (CurveDesc in FUN_00414550)
    # Replaces 'lea edx, [ecx + eax + 0xac]' (7 bytes) at 0x00414564
    # Output: edx = CurveDesc*. Must preserve EAX (LevelDesc*) and ECX
    a = Asm(); va_desc2 = a.start
    a.raw(b"\x83\x7E\x1C\x03")              # cmp dword ptr [esi + 0x1c], 3
    jl_desc2 = len(a.b); a.raw(b"\x7C\x00") # jl vanilla
    a.raw(b"\x51\x50")                      # push ecx ; push eax (PRESERVE)
    a.raw(b"\xFF\x76\x1C\x50")              # push dword ptr [esi + 0x1c] ; push eax
    a.raw(b"\xFF\x15" + struct.pack("<I", va_ptr_getdesc)) # call [ZEP_GetCurveDesc]
    a.raw(b"\x83\xC4\x08")                  # add esp, 8
    a.raw(b"\x89\xC2")                      # mov edx, eax (result in edx)
    a.raw(b"\x58\x59")                      # pop eax ; pop ecx (RESTORE)
    a.raw(b"\xC3")                          # ret
    a.b[jl_desc2+1] = len(a.b) - (jl_desc2+2) # vanilla:
    a.raw(b"\x8D\x94\x01\xAC\x00\x00\x00")  # lea edx, [ecx + eax + 0xac]
    a.raw(b"\xC3")                          # ret
    emit(a)

    # Cave E: va_desc3 (CurveDesc in FUN_004044d0)
    # Replaces 'lea ebx, [edx + eax + 0xac]' (7 bytes) at 0x004044E1
    # Output: ebx = CurveDesc*. Must preserve EAX (LevelDesc*), ECX (Curve*), and EDX
    a = Asm(); va_desc3 = a.start
    a.raw(b"\x83\x79\x1C\x03")              # cmp dword ptr [ecx + 0x1c], 3
    jl_desc3 = len(a.b); a.raw(b"\x7C\x00") # jl vanilla
    a.raw(b"\x51\x52\x50")                  # push ecx ; push edx ; push eax (PRESERVE)
    a.raw(b"\xFF\x71\x1C\x50")              # push dword ptr [ecx + 0x1c] ; push eax
    a.raw(b"\xFF\x15" + struct.pack("<I", va_ptr_getdesc)) # call [ZEP_GetCurveDesc]
    a.raw(b"\x83\xC4\x08")                  # add esp, 8
    a.raw(b"\x89\xC3")                      # mov ebx, eax (result in ebx)
    a.raw(b"\x58\x5A\x59")                  # pop eax ; pop edx ; pop ecx (RESTORE)
    a.raw(b"\xC3")                          # ret
    a.b[jl_desc3+1] = len(a.b) - (jl_desc3+2) # vanilla:
    a.raw(b"\x8D\x9C\x02\xAC\x00\x00\x00")  # lea ebx, [edx + eax + 0xac]
    a.raw(b"\xC3")                          # ret
    emit(a)

    # Cave F: va_clamp (Speed Loop Clamp in FUN_0041a500)
    # Replaces 'mov ecx, [esi + 0x8c]' (6 bytes) at 0x0041A823
    a = Asm(); va_clamp = a.start
    a.raw(b"\x8B\x8E\x8C\x00\x00\x00")      # mov ecx, dword ptr [esi + 0x8c]
    a.raw(b"\x83\xF9\x03")                  # cmp ecx, 3
    jle_clamp = len(a.b); a.raw(b"\x7E\x00")# jle clamp_ok
    a.raw(b"\xB9\x03\x00\x00\x00")          # mov ecx, 3
    a.b[jle_clamp+1] = len(a.b) - (jle_clamp+2) # clamp_ok:
    a.raw(b"\xC3")                          # ret
    emit(a)

    # Cave G, H, I: HoleMgr dispatches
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

    # Swap curve count
    wr(SWAP_VA, b"\xE8" + struct.pack("<i", va_swap - (SWAP_VA + 5)))

    # BindExtras hook
    wr(BIND_VA, b"\xE9" + struct.pack("<i", va_bind - (BIND_VA + 5)))

    # CurveDesc routing hooks (5 bytes call + 2 bytes nop)
    wr(DESC_SITE1, b"\xE8" + struct.pack("<i", va_desc1 - (DESC_SITE1 + 5)) + b"\x90\x90")
    wr(DESC_SITE2, b"\xE8" + struct.pack("<i", va_desc2 - (DESC_SITE2 + 5)) + b"\x90\x90")
    wr(DESC_SITE3, b"\xE8" + struct.pack("<i", va_desc3 - (DESC_SITE3 + 5)) + b"\x90\x90")

    # StartLevel speed loop clamp (5 bytes call + 1 byte nop)
    wr(CLAMP_SITE, b"\xE8" + struct.pack("<i", va_clamp - (CLAMP_SITE + 5)) + b"\x90")

    # HoleMgr dispatches
    for va in HOLE_FUNCS:
        start_va, n = va_hole[va]
        wr(va, b"\xE9" + struct.pack("<i", start_va - (va + 5)) + b"\x90" * (n - 5))

    pe.save(dst)
    print(f"[DONE] Stage 2 applied cleanly -> {dst} (.zep2 @0x{new_sec.virtual_address + pe.image_base:08X})")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    patch_extrapath_stage2(sys.argv[1], sys.argv[2])
