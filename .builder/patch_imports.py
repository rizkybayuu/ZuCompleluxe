"""patch_imports.py - Injects static PE imports for sidecar DLLs into section .zdata.

Adds a pure data section '.zdata' (characteristics 0xC0000040: READ | WRITE, non-executable).
Constructs a new Import Directory containing:
  - All existing descriptors from vanilla Zuma.exe
  - New descriptor for zumaextrapath.dll (ZEP_BindExtras, ZEP_AddHole, ZEP_SetHolePercent, ZEP_SetHoleSomething, ZEP_LevelStart)
  - New descriptor for zumawebp.dll (Anim_PreDraw, Anim_LoadImage)
  - Null terminator descriptor
  - ILT, IAT, Hint/Name tables, and DLL name strings
  - Reserved space for 11-ball color data cave relocation
Points DataDirectory[1] to the new Import Directory.
Zeros out Bound Import Directory (DataDirectory[11]).
Keeps original Entry Point intact (NO entry point hijacking).
"""

import sys
import os
import struct

sys.path.append(os.path.dirname(__file__))
from pe_util import PEFile, align

NEW_DLLS = [
    ('zumaextrapath.dll', [
        'ZEP_BindExtras',
        'ZEP_AddHole',
        'ZEP_SetHolePercent',
        'ZEP_SetHoleSomething',
        'ZEP_ExtraCount',
        'ZEP_GetCurveDesc'
    ]),
    ('zumawebp.dll', [
        'Anim_PreDraw',
        'Anim_LoadImage'
    ]),
    ('zumaextracolor.dll', [
        'ZEC_ExtractAll',
        'ZEC_GetBallImage',
        'ZEC_GetBombImage',
        'ZEC_GetLightImage',
        'ZEC_GetPowerupImage',
        'ZEC_ApplyColors'
    ])
]

# Section characteristics: IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE | IMAGE_SCN_CNT_INITIALIZED_DATA
ZDATA_CHARS = 0xC0000040
ZDATA_RESERVE_SIZE = 0x2000  # 8192 bytes (leaves >7KB for data cave relocation)

def patch_imports(src_path, dst_path):
    pe = PEFile(src_path)

    # Check idempotency guard
    if pe.find_section_by_name('.zdata'):
        # Already patched
        print("[INFO] Section .zdata already present in executable.")
        if src_path != dst_path:
            pe.save(dst_path)
        return

    # 1. Parse existing import descriptors
    imp_dir = pe.data_directories[1]
    imp_rva = imp_dir['rva']
    imp_off = pe.rva_to_offset(imp_rva)
    if imp_off is None:
        sys.exit("[ABORT] Cannot locate existing import directory in PE.")

    old_descs = []
    while True:
        desc_bytes = bytes(pe.data[imp_off + len(old_descs) * 20 : imp_off + (len(old_descs) + 1) * 20])
        oft, ts, fc, name_rva, ft = struct.unpack_from('<IIIII', desc_bytes)
        if oft == 0 and ts == 0 and fc == 0 and name_rva == 0 and ft == 0:
            break
        old_descs.append(desc_bytes)

    print(f"[OK] Found {len(old_descs)} existing import descriptors.")

    # 2. Determine new section RVA
    last_sec = max(pe.sections, key=lambda s: s.virtual_address)
    new_rva = align(last_sec.virtual_address + max(last_sec.virtual_size, last_sec.raw_size), pe.section_alignment)

    # 3. Build .zdata content
    blob = bytearray()

    # Descriptors: old_descs + new_dlls + null terminator
    num_descs = len(old_descs) + len(NEW_DLLS) + 1
    desc_table_size = num_descs * 20
    blob.extend(b'\x00' * desc_table_size)

    # Copy old descriptors into blob
    for i, d in enumerate(old_descs):
        blob[i * 20 : (i + 1) * 20] = d

    # Place DLL names
    dll_name_rvas = {}
    for dll_name, _ in NEW_DLLS:
        dll_name_rvas[dll_name] = new_rva + len(blob)
        blob.extend(dll_name.encode('ascii') + b'\x00')
    while len(blob) % 4 != 0:
        blob.append(0)

    # Place Hint/Name entries
    hint_name_rvas = {}
    for dll_name, funcs in NEW_DLLS:
        hint_name_rvas[dll_name] = {}
        for fn in funcs:
            hint_name_rvas[dll_name][fn] = new_rva + len(blob)
            hn = struct.pack('<H', 0) + fn.encode('ascii') + b'\x00'
            if len(hn) % 2 != 0:
                hn += b'\x00'
            blob.extend(hn)
    while len(blob) % 4 != 0:
        blob.append(0)

    # Place ILT and IAT entries
    ilt_rvas = {}
    iat_rvas = {}
    for dll_name, funcs in NEW_DLLS:
        ilt_rvas[dll_name] = new_rva + len(blob)
        for fn in funcs:
            blob.extend(struct.pack('<I', hint_name_rvas[dll_name][fn]))
        blob.extend(struct.pack('<I', 0))  # null terminator

        iat_rvas[dll_name] = new_rva + len(blob)
        for fn in funcs:
            blob.extend(struct.pack('<I', hint_name_rvas[dll_name][fn]))
        blob.extend(struct.pack('<I', 0))  # null terminator

    # Fill new descriptors in the descriptor table
    cur_desc_idx = len(old_descs)
    for dll_name, _ in NEW_DLLS:
        desc = struct.pack('<IIIII',
                           ilt_rvas[dll_name],
                           0, 0,
                           dll_name_rvas[dll_name],
                           iat_rvas[dll_name])
        blob[cur_desc_idx * 20 : (cur_desc_idx + 1) * 20] = desc
        cur_desc_idx += 1

    # Pad blob to reserve size
    if len(blob) < ZDATA_RESERVE_SIZE:
        blob.extend(b'\x00' * (ZDATA_RESERVE_SIZE - len(blob)))

    # 4. Add section .zdata
    new_sec = pe.add_section('.zdata', blob, ZDATA_CHARS, virtual_size=ZDATA_RESERVE_SIZE)
    print(f"[OK] Section .zdata added: RVA=0x{new_sec.virtual_address:08X}, "
          f"VSz=0x{new_sec.virtual_size:X}, Chars=0x{new_sec.characteristics:08X}")

    # 5. Update DataDirectories
    pe.set_data_directory(1, new_rva, desc_table_size)
    if len(pe.data_directories) > 11:
        pe.set_data_directory(11, 0, 0)  # Bound Import Directory

    # Save output
    pe.save(dst_path)
    print(f"[DONE] Imports successfully injected -> {dst_path}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("Usage: python patch_imports.py <input_exe> <output_exe>")
    patch_imports(sys.argv[1], sys.argv[2])
