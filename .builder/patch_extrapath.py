"""patch_extrapath.py - STAGE 1 of 4th..10th curve path support for Zuma Deluxe.

Usage: python patch_extrapath.py <Zuma_in.exe> <Zuma_out.exe>
(Input: Zuma.exe output from build_mod_exe.py / patch_anim_hook.py. in and out can be the same file.)

STAGE 1 DOES NOT add new paths. Its purpose: relocate Board's Curve pointer array
(which originally only fits 3 + 3 staging curves) to a heap array with capacity of 10, WITHOUT altering gameplay behavior.
Section .zep is PURE RX CODE (characteristics 0x60000020: CODE | EXECUTE | READ).
No entry point stubs, no entry point hijacking.
"""

import sys
import os
import struct

sys.path.append(os.path.dirname(__file__))
from pe_util import PEFile, align

# ----------------------------------------------------------------------------- Site table
OPNEW_VA   = 0x004D1915     # operator new(size), cdecl
CTOR_HOOK  = 0x00418AF1     # 'push 0x12c' immediately after 6 Curve construction loop in Board ctor
CTOR_BACK  = CTOR_HOOK + 5
CTOR_EXPECT = bytes.fromhex("682C010000")

SWAP_VA    = 0x004055B0     # start of Curve swap region in FUN_00405590 .. 0x4055F7
SWAP_LEN   = 0x48
SWAP_NEXT  = bytes.fromhex("8B8EF8000000" "E8EDF6FFFF")  # mov ecx,[esi+0xf8] ; call 0x404cf0 (immediately after region)
SWAP_NEXT_VA = 0x004055F8

# Original swap region content (validated byte-by-byte)
SWAP_EXPECT = bytes.fromhex(
    "8B5668" "8B465C" "89565C" "894668"          # swap [5c]<->[68]
    "8B4E78" "8B4674" "894E74" "894678"          # swap [74]<->[78]
    "8B566C" "8B4660" "895660" "89466C"          # swap [60]<->[6c]
    "8B4E78" "8B4674" "894E74" "894678"
    "8B5670" "8B4664" "895664" "894670"          # swap [64]<->[70]
    "8B4E78" "8B4674" "894E74" "894678")
assert len(SWAP_EXPECT) == SWAP_LEN
SWAP_NEW = bytes.fromhex(
    "8B566C" "8B4668" "895668" "89466C"          # swap active<->staging base
    "8B4E78" "8B4674" "894E74" "894678"          # swap [74]<->[78] (three original swaps = one swap)
    "8B4668"                                     # mov eax,[esi+0x68]  (new active base)
    "8B08" "894E5C"                              # [5c] = A[0]
    "8B4804" "894E60"                            # [60] = A[1]
    "8B4808" "894E64")                           # [64] = A[2]
SWAP_NEW += b"\x90" * (SWAP_LEN - len(SWAP_NEW))

# ACTIVE loop sites: (va, original bytes, new bytes)
ACTIVE = {
    0x00408016: "8D565C", 0x0040918D: "8D5E5C", 0x004091C4: "8D7E5C", 0x004093A1: "8D5E5C",
    0x00413D17: "8D4E5C", 0x00416B90: "8D565C", 0x004173A5: "8D5E5C", 0x0041A7C2: "8D465C",
    0x0041C710: "8D465C", 0x0041C747: "8D465C", 0x004214A6: "8D5E5C", 0x0042173B: "8D7E5C",
    0x004218A3: "8D5E5C", 0x00421966: "8D7B5C", 0x0042199F: "83C35C", 0x004219D0: "8D4B5C",
    0x00421A89: "8D565C", 0x00421B49: "8D7E5C", 0x00421C91: "8D5E5C",
}
# STAGING loop sites: lea reg,[esi+0x68] -> mov reg,[esi+0x6c]
STAGING = {0x00418CED: "8D7E68", 0x00418D40: "8D4668", 0x00418D90: "8D5E68"}
# Board Destructor: mov ecx,[edi] (staging) -> xor ecx,ecx
DTOR_VA, DTOR_EXPECT, DTOR_NEW = 0x00419EDD, "8B0F", "33C9"

# 4 transition / effect loop sites using 0x5c immediate variable offset
EXTRA_LOOPS = {
    0x004262B0: (bytes.fromhex("8B4D088B0C01"), bytes.fromhex("8B48688B0C99"), "Site 1 (0x4262B0) loop curve"),
    0x00428390: (bytes.fromhex("8B56048B45FC8B0C10"), bytes.fromhex("8B56048B52688B0C9A"), "Site 2 (0x428390) loop curve"),
    0x00428B37: (bytes.fromhex("BB5C0000008D642400"), bytes.fromhex("8B5E048B5B68909090"), "Site 3 (0x428B37) init ebx=A"),
    0x00428B40: (bytes.fromhex("8B4E048B0C0B"), bytes.fromhex("8B0CBB909090"), "Site 3 (0x428B40) loop curve 1"),
    0x00428B4B: (bytes.fromhex("8B56048B0C13"), bytes.fromhex("8B0CBB909090"), "Site 3 (0x428B4B) loop curve 2"),
    0x00428B67: (bytes.fromhex("83C304"), bytes.fromhex("909090"), "Site 3 (0x428B67) nop add ebx,4"),
    0x00429499: (bytes.fromhex("BF5C0000008BFF"), bytes.fromhex("8B7E048B7F6890"), "Site 4 (0x429499) init edi=A"),
    0x004294A0: (bytes.fromhex("83FF5C"), bytes.fromhex("83FB00"), "Site 4 (0x4294A0) cmp ebx, 0"),
    0x004294AC: (bytes.fromhex("8B5604518B0C3A"), bytes.fromhex("518B0C9F909090"), "Site 4 (0x4294AC) loop curve"),
    0x004294C5: (bytes.fromhex("83C704"), bytes.fromhex("909090"), "Site 4 (0x4294C5) nop add edi,4"),
}

# HoleMgr allocation and construction patches (capacity 10 holes, total size 0x308)
HOLEMGR_PATCHES = {
    0x00418B15: (bytes.fromhex("682C010000"), bytes.fromhex("6808030000"), "HoleMgr staging alloc (push 0x308)"),
    0x0040DED7: (bytes.fromhex("6A03"), bytes.fromhex("6A0A"), "HoleMgr ctor __ehvec_ctor (push 10)"),
    0x0040DFB1: (bytes.fromhex("6A03"), bytes.fromhex("6A0A"), "HoleMgr dtor __ehvec_dtor (push 10)"),
}

def active_new(orig):
    b = bytearray.fromhex(orig)
    if b[0] == 0x8D:
        return bytes([0x8B, b[1], 0x68])
    if b[0] == 0x83 and b[1] == 0xC3:
        return bytes([0x8B, 0x5B, 0x68])
    raise ValueError(orig)

def staging_new(orig):
    b = bytearray.fromhex(orig)
    return bytes([0x8B, b[1], 0x6C])

def build_ctor_cave(va, back_va):
    c = bytearray()
    def call(target):
        c.extend(b"\xE8"); c.extend(struct.pack("<i", target - (va + len(c) + 4)))
    c += b"\x60"                                             # pushad
    c += b"\x6A\x28"; call(OPNEW_VA); c += b"\x83\xC4\x04"   # A = new(40)
    c += b"\x89\xC7"                                         # mov edi,eax
    c += b"\x6A\x28"; call(OPNEW_VA); c += b"\x83\xC4\x04"   # S = new(40)
    c += b"\x89\xC3"                                         # mov ebx,eax
    c += b"\x31\xC0"                                         # xor eax,eax
    for d in range(0x0C, 0x28, 4): c += b"\x89\x47" + bytes([d])   # A[3..9] = 0
    for d in range(0x0C, 0x28, 4): c += b"\x89\x43" + bytes([d])   # S[3..9] = 0
    c += b"\x8B\x46\x5C\x89\x07"                             # A[0] = [esi+5c]
    c += b"\x8B\x46\x60\x89\x47\x04"                         # A[1] = [esi+60]
    c += b"\x8B\x46\x64\x89\x47\x08"                         # A[2] = [esi+64]
    c += b"\x8B\x46\x68\x89\x03"                             # S[0] = [esi+68]
    c += b"\x8B\x46\x6C\x89\x43\x04"                         # S[1] = [esi+6c]
    c += b"\x8B\x46\x70\x89\x43\x08"                         # S[2] = [esi+70]
    c += b"\x89\x7E\x68"                                     # [esi+68] = A
    c += b"\x89\x5E\x6C"                                     # [esi+6c] = S
    c += b"\x61"                                             # popad
    c += b"\x68\x08\x03\x00\x00"                             # push 0x308 (active HoleMgr allocation)
    c += b"\xE9" + struct.pack("<i", back_va - (va + len(c) + 5))
    return bytes(c)

ZEP_CHARS = 0x60000020  # IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ

def patch_extrapath(src, dst):
    pe = PEFile(src)

    if pe.find_section_by_name('.zep'):
        print("[INFO] Section .zep already present in executable.")
        if src != dst:
            pe.save(dst)
        return

    # 1. Validate ALL sites before writing anything
    bad = []
    def check(va, expect, what):
        off = pe.va_to_offset(va)
        if off is None:
            bad.append(f"  {what} @0x{va:08X}: address outside PE")
            return
        got = bytes(pe.data[off:off + len(expect)])
        if got != expect:
            bad.append(f"  {what} @0x{va:08X}: got {got.hex(' ')} | expected {expect.hex(' ')}")

    for va, orig in ACTIVE.items():  check(va, bytes.fromhex(orig), "active loop")
    for va, orig in STAGING.items(): check(va, bytes.fromhex(orig), "staging loop")
    for va, (orig, _new, what) in EXTRA_LOOPS.items(): check(va, orig, what)
    for va, (orig, _new, what) in HOLEMGR_PATCHES.items(): check(va, orig, what)
    check(DTOR_VA, bytes.fromhex(DTOR_EXPECT), "Board destructor")
    check(CTOR_HOOK, CTOR_EXPECT, "Board ctor")
    check(SWAP_VA, SWAP_EXPECT, "Curve swap")
    check(SWAP_NEXT_VA, SWAP_NEXT, "after swap")
    check(OPNEW_VA, bytes.fromhex("568B742408"), "operator new")

    if bad:
        sys.exit("[ABORT] Byte mismatch - nothing written:\n" + "\n".join(bad))
    print(f"[OK] All sites validated: {len(ACTIVE)} active loops, {len(STAGING)} staging loops, {len(EXTRA_LOOPS)} immediate loop sites, dtor, ctor, swap")

    # 2. Build .zep section content: PURE RX CODE (ctor cave)
    last_sec = max(pe.sections, key=lambda s: s.virtual_address)
    new_rva = align(last_sec.virtual_address + max(last_sec.virtual_size, last_sec.raw_size), pe.section_alignment)
    new_va = pe.image_base + new_rva

    blob = bytearray()
    va_cave = new_va
    blob.extend(build_ctor_cave(va_cave, CTOR_BACK))

    # 3. Add section .zep (0x60000020: CODE | EXECUTE | READ)
    new_sec = pe.add_section('.zep', blob, ZEP_CHARS)
    print(f"[OK] Section .zep added: RVA=0x{new_sec.virtual_address:08X}, "
          f"VSz=0x{new_sec.virtual_size:X}, Chars=0x{new_sec.characteristics:08X}")

    # 4. Apply code patches
    def wr(va, data_bytes):
        off = pe.va_to_offset(va)
        pe.data[off:off + len(data_bytes)] = data_bytes

    for va, orig in ACTIVE.items():  wr(va, active_new(orig))
    for va, orig in STAGING.items(): wr(va, staging_new(orig))
    for va, (_orig, new, _what) in EXTRA_LOOPS.items(): wr(va, new)
    for va, (_orig, new, _what) in HOLEMGR_PATCHES.items(): wr(va, new)
    wr(DTOR_VA, bytes.fromhex(DTOR_NEW))
    wr(SWAP_VA, SWAP_NEW)
    wr(CTOR_HOOK, b"\xE9" + struct.pack("<i", va_cave - (CTOR_HOOK + 5)))

    # Original vanilla entry point remains untouched!
    pe.save(dst)
    print(f"[DONE] Stage 1 applied -> {dst} (ctor cave 0x{va_cave:08X})")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    patch_extrapath(sys.argv[1], sys.argv[2])
