"""test_aob_scan.py - Acceptance Test Suite for site_resolver.py and ExtraPath Pipeline.

Executes 5 strict acceptance gates:
1. Cryptographic Hash Validation of Input baseline (base/Zuma.exe), Output golden (binary/Zuma.exe),
   and live game mod binaries (Recompiled Mod/).
2. Resolver Execution & Nominal VA Assertions: calls resolve_all_sites('base/Zuma.exe')
   and asserts all 48 sites match nominal baseline VAs.
3. Negative Tests:
   a) Mutated base binary aborts with ValueError (hash enforcement).
   b) Patched binary (binary/Zuma.exe) fails pattern scan with RuntimeError.
4. Bidirectional Byte-by-Byte Diff Audit against live resolver output:
   - Zero unowned modified bytes in .text.
   - Zero unmodified / ghost sites in manifest.
"""

import sys
import os
import hashlib
import subprocess
import pefile

# Add .builder to sys.path
sys.path.append(os.path.join(os.path.dirname(__file__), "..", ".builder"))
from site_resolver import resolve_all_sites, EXPECTED_BASE_SHA256

EXPECTED_OUTPUT_SHA256     = "D95CA6B035DD2BDF39F498C4FB43A12FF10E738C5B01DDD7D1350722A9F2245F"
EXPECTED_EXTRAPATH_SHA256  = "099450957C2A3D2455055B5EFA6DAEDAA7935CE6013E6779493EFB314D8C42D4"
EXPECTED_EXTRACOLOR_SHA256 = "5143896AC63646EBA343403B0ACE9AC375DCAADCB49F3FE8745530D9B6419604"
EXPECTED_WEBP_SHA256       = "DB959D1003E35E8D605933AD70DA47D05F4701D536A6A2923DCBFF45ABDB6709"

# Nominal baseline VAs (audited ground-truth for Zuma Deluxe v1.0.0.1)
NOMINAL_TABLE = {
    'STAGE2_BALL_SET_WAYPOINT': 0x00401D20,
    'STAGE2_BALL_GET_WAYPOINT': 0x00401D40,
    'STAGE2_HOLE_HOOK1': 0x00402790,
    'STAGE2_HOLE_HOOK2': 0x00402810,
    'STAGE2_HOLE_HOOK3': 0x00402860,
    'STAGE2_DESC_SITE3': 0x004044E1,
    'COUNT_FN':          0x00404CF0,
    'STAGE1_SWAP_REGION':0x004055B0,
    'STAGE2_SWAP_COUNT': 0x004055FE,
    'STAGE2_OVERLAY_DRAW':      0x00405AF0,
    'STAGE2_HOLE_BG_END':       0x0040727C,
    'STAGE2_HOLE_DRAW_LOOP':    0x00407290,
    'STAGE2_STATIC_BOARD_DRAW': 0x00407304,
    'STAGE1_ACTIVE_01':  0x00408016,
    'STAGE1_ACTIVE_02':  0x0040918D,
    'STAGE1_ACTIVE_03':  0x004091C4,
    'STAGE1_ACTIVE_04':  0x004093A1,
    'STAGE1_HOLEMGR_EH_CTOR': 0x0040DED7,
    'STAGE1_HOLEMGR_EH_DTOR': 0x0040DFB1,
    'STAGE2_TREASURE_CLAMP_A': 0x00413D0B,
    'STAGE1_ACTIVE_05':  0x00413D17,
    'STAGE2_TREASURE_CLAMP_B': 0x00413D48,
    'STAGE2_DESC_SITE2': 0x00414564,
    'STAGE1_ACTIVE_06':  0x00416B90,
    'STAGE1_ACTIVE_07':  0x004173A5,
    'STAGE2_DESC_SITE1': 0x004173F9,
    'STAGE1_CTOR_HOOK':  0x00418AF1,
    'STAGE1_HOLEMGR_ALLOC': 0x00418B15,
    'STAGE2_BIND_VA':    0x00418CE8,
    'STAGE1_STAGING_1':  0x00418CED,
    'STAGE1_STAGING_2':  0x00418D40,
    'STAGE1_STAGING_3':  0x00418D90,
    'STAGE1_DTOR_VA':    0x00419EDD,
    'STAGE1_ACTIVE_08':  0x0041A7C2,
    'STAGE2_CLAMP_SITE': 0x0041A823,
    'STAGE1_ACTIVE_09':  0x0041C710,
    'STAGE1_ACTIVE_10':  0x0041C747,
    'STAGE1_ACTIVE_11':  0x004214A6,
    'STAGE1_ACTIVE_12':  0x0042173B,
    'STAGE1_ACTIVE_13':  0x004218A3,
    'STAGE1_ACTIVE_14':  0x00421966,
    'STAGE1_ACTIVE_15':  0x0042199F,
    'STAGE1_ACTIVE_16':  0x004219D0,
    'STAGE1_ACTIVE_17':  0x00421A89,
    'STAGE1_ACTIVE_18':  0x00421B49,
    'STAGE2_DESCRESET_CLAMP_A': 0x00421BF7,
    'STAGE2_DESCRESET_CLAMP_B': 0x00421C61,
    'STAGE1_ACTIVE_19':  0x00421C91,
    'STAGE1_EXTRA1':     0x004262B0,
    'STAGE1_EXTRA2':     0x00428390,
    'STAGE1_EXTRA3_BASE':0x00428B37,
    'STAGE1_EXTRA3_SUB1':0x00428B40,
    'STAGE1_EXTRA3_SUB2':0x00428B4B,
    'STAGE1_EXTRA3_SUB3':0x00428B67,
    'STAGE1_EXTRA4_BASE':0x00429499,
    'STAGE1_EXTRA4_SUB1':0x004294A0,
    'STAGE1_EXTRA4_SUB2':0x004294AC,
    'STAGE1_EXTRA4_SUB3':0x004294C5,
    'STAGE1_HOLEMGR_CREDITS_ALLOC': 0x004304E8,
    'STAGE1_OPNEW':      0x004D1915,
    'CURVE_CTOR':        0x00414290,
    'CURVEDESC_CTOR':    0x00406B20,
    'STR_ASSIGN':        0x00409B00,
    'CURVE_INIT':        0x004173E0,
}

# Site write spans (lengths in bytes)
SITE_WRITE_SPANS = {
    'STAGE2_BALL_SET_WAYPOINT': 32,
    'STAGE2_BALL_GET_WAYPOINT': 32,
    'STAGE2_HOLE_HOOK1': 6,
    'STAGE2_HOLE_HOOK2': 6,
    'STAGE2_HOLE_HOOK3': 6,
    'STAGE2_DESC_SITE3': 7,
    'STAGE2_SWAP_COUNT': 5,
    'STAGE2_OVERLAY_DRAW':      6,
    'STAGE2_HOLE_BG_END':       5,
    'STAGE2_HOLE_DRAW_LOOP':    9,
    'STAGE2_STATIC_BOARD_DRAW': 5,
    'STAGE2_DESC_SITE2': 7,
    'STAGE2_DESC_SITE1': 7,
    'STAGE2_BIND_VA':    5,
    'STAGE2_CLAMP_SITE': 6,
    'STAGE2_TREASURE_CLAMP_A': 6,
    'STAGE2_TREASURE_CLAMP_B': 6,
    'STAGE2_DESCRESET_CLAMP_A': 6,
    'STAGE2_DESCRESET_CLAMP_B': 6,
    'STAGE1_CTOR_HOOK':  5,
    'STAGE1_SWAP_REGION':0x48,
    'STAGE1_DTOR_VA':    2,
    'STAGE1_HOLEMGR_ALLOC':   5,
    'STAGE1_HOLEMGR_CREDITS_ALLOC': 5,
    'STAGE1_HOLEMGR_EH_CTOR': 2,
    'STAGE1_HOLEMGR_EH_DTOR': 2,
    'STAGE1_STAGING_1':  3,
    'STAGE1_STAGING_2':  3,
    'STAGE1_STAGING_3':  3,
    'STAGE1_EXTRA1':     6,
    'STAGE1_EXTRA2':     9,
    'STAGE1_EXTRA3_BASE':9,
    'STAGE1_EXTRA3_SUB1':6,
    'STAGE1_EXTRA3_SUB2':6,
    'STAGE1_EXTRA3_SUB3':3,
    'STAGE1_EXTRA4_BASE':7,
    'STAGE1_EXTRA4_SUB1':3,
    'STAGE1_EXTRA4_SUB2':7,
    'STAGE1_EXTRA4_SUB3':3,
    'STAGE1_ACTIVE_01':  3,
    'STAGE1_ACTIVE_02':  3,
    'STAGE1_ACTIVE_03':  3,
    'STAGE1_ACTIVE_04':  3,
    'STAGE1_ACTIVE_05':  3,
    'STAGE1_ACTIVE_06':  3,
    'STAGE1_ACTIVE_07':  3,
    'STAGE1_ACTIVE_08':  3,
    'STAGE1_ACTIVE_09':  3,
    'STAGE1_ACTIVE_10':  3,
    'STAGE1_ACTIVE_11':  3,
    'STAGE1_ACTIVE_12':  3,
    'STAGE1_ACTIVE_13':  3,
    'STAGE1_ACTIVE_14':  3,
    'STAGE1_ACTIVE_15':  3,
    'STAGE1_ACTIVE_16':  3,
    'STAGE1_ACTIVE_17':  3,
    'STAGE1_ACTIVE_18':  3,
    'STAGE1_ACTIVE_19':  3,
}

def main():
    base_exe   = os.path.join(os.path.dirname(__file__), "..", "base", "Zuma.exe")
    out_exe    = os.path.join(os.path.dirname(__file__), "..", "binary", "Zuma.exe")
    recomp_exe = os.path.join(os.path.dirname(__file__), "..", "..", "Zuma Deluxe - Recompiled Mod", "Zuma.exe")
    dll_path   = os.path.join(os.path.dirname(__file__), "..", "binary", "zumaextrapath.dll")
    dll_color  = os.path.join(os.path.dirname(__file__), "..", "binary", "zumaextracolor.dll")
    dll_webp   = os.path.join(os.path.dirname(__file__), "..", "binary", "zumawebp.dll")

    print("=== GATE 1: CRYPTOGRAPHIC HASH VERIFICATION ===")
    def check_hash(path, expected, name):
        with open(path, 'rb') as f:
            h = hashlib.sha256(f.read()).hexdigest().upper()
        print(f"  {name:30s}: {h}")
        assert h == expected, f"Hash mismatch for {name}: got {h}, expected {expected}"
        return h

    check_hash(base_exe, EXPECTED_BASE_SHA256, "Input base/Zuma.exe")
    check_hash(out_exe, EXPECTED_OUTPUT_SHA256, "Output binary/Zuma.exe")
    if os.path.isfile(recomp_exe):
        check_hash(recomp_exe, EXPECTED_OUTPUT_SHA256, "Live Recompiled Mod/Zuma.exe")
    if os.path.isfile(dll_path):
        check_hash(dll_path, EXPECTED_EXTRAPATH_SHA256, "binary/zumaextrapath.dll")
    if os.path.isfile(dll_color):
        check_hash(dll_color, EXPECTED_EXTRACOLOR_SHA256, "binary/zumaextracolor.dll")
    if os.path.isfile(dll_webp):
        check_hash(dll_webp, EXPECTED_WEBP_SHA256, "binary/zumawebp.dll")
    print("  [PASS] Gate 1: Cryptographic hash checks passed.\n")

    print("=== GATE 2: RESOLVER EXECUTION & NOMINAL VA ASSERTIONS ===")
    resolved = resolve_all_sites(base_exe, enforce_hash=True)
    assert len(resolved) == 64, f"Expected 64 resolved sites, got {len(resolved)}"
    assert set(resolved.keys()) == set(NOMINAL_TABLE.keys()), "Site name mismatch"

    for name, expected_va in NOMINAL_TABLE.items():
        actual_va = resolved[name]
        assert actual_va == expected_va, f"{name}: resolved 0x{actual_va:08X} != nominal 0x{expected_va:08X}"
    print(f"  [PASS] Gate 2: All 64 sites resolved dynamically and match nominal VAs 1:1.\n")

    print("=== GATE 3: NEGATIVE TESTS (TAMPER & PATCHED REJECTION) ===")
    # 3a. Tampered input must raise ValueError
    tampered_bytes = bytearray(open(base_exe, 'rb').read())
    tampered_bytes[0x200] ^= 0xFF
    try:
        from pe_util import PEFile
        tampered_pe = PEFile(tampered_bytes)
        resolve_all_sites(tampered_pe, enforce_hash=True)
        assert False, "Failed to reject tampered binary"
    except ValueError as e:
        print(f"  [PASS] 3a. Tampered binary rejected correctly: {e}")

    # 3b. Patched binary must fail AOB scan when enforce_hash=False
    try:
        resolve_all_sites(out_exe, enforce_hash=False)
        assert False, "Failed to reject patched binary during pattern scan"
    except RuntimeError as e:
        print(f"  [PASS] 3b. Patched binary rejected by AOB scan correctly: {e}\n")

    print("=== GATE 4: BIDIRECTIONAL BYTE-BY-BYTE DIFF AUDIT (PROVING diff == write_log) ===")
    # Generate fresh ExtraPath-only image
    temp_ep = "temp_audit_ep.exe"
    patch_imports_script = os.path.join(os.path.dirname(__file__), "patch_imports.py")
    try:
        subprocess.run(['python', patch_imports_script, base_exe, temp_ep], check=True, stdout=subprocess.DEVNULL)
        from patch_extrapath import patch_extrapath
        from patch_extrapath_stage2 import patch_extrapath_stage2

        log_stage1 = patch_extrapath(temp_ep, temp_ep)
        log_stage2 = patch_extrapath_stage2(temp_ep, temp_ep)

        assert len(log_stage1) == 39, f"Expected 39 sites in Stage 1 write log, got {len(log_stage1)}"
        assert len(log_stage2) == 19, f"Expected 19 sites in Stage 2 write log, got {len(log_stage2)}"
        total_write_log = log_stage1 + log_stage2
        assert len(total_write_log) == 58, f"Expected 58 sites in total write log, got {len(total_write_log)}"

        pe_base = pefile.PE(base_exe)
        pe_ep   = pefile.PE(temp_ep)
        text_base = next(s for s in pe_base.sections if s.Name.startswith(b'.text'))
        text_ep   = next(s for s in pe_ep.sections if s.Name.startswith(b'.text'))
        d_base = bytes(text_base.get_data())
        d_ep   = bytes(text_ep.get_data())
        text_va = pe_base.OPTIONAL_HEADER.ImageBase + text_base.VirtualAddress

        # A) Verify diff(.text) is 100% owned by the union of write_log (no unowned diffs)
        log_spans = {name: (va, len(new)) for name, va, exp, new in total_write_log}
        unowned_bytes = []
        diff_count = 0
        for i in range(len(d_base)):
            if d_base[i] != d_ep[i]:
                diff_count += 1
                va = text_va + i
                owned = any(sva <= va < sva + slen for sva, slen in log_spans.values())
                if not owned:
                    unowned_bytes.append(hex(va))

        print(f"  Total modified bytes in .text: {diff_count}")
        print(f"  Total unowned modified bytes in .text: {len(unowned_bytes)}")
        assert len(unowned_bytes) == 0, f"Unowned modified bytes: {unowned_bytes}"

        # B) Verify every site in write_log has real diffs and exact byte match in temp_ep
        unmodified_sites = []
        content_mismatches = []
        length_mismatches = []
        for name, va, exp, new in total_write_log:
            if len(new) != len(exp):
                length_mismatches.append(f"{name}: len(new)={len(new)} != len(exp)={len(exp)}")
            rva = va - text_va
            site_has_diff = any(d_base[rva + k] != d_ep[rva + k] for k in range(len(new)))
            if not site_has_diff:
                unmodified_sites.append(name)
            if d_ep[rva : rva + len(new)] != new:
                content_mismatches.append(name)

        print(f"  Length mismatches (new != expect): {len(length_mismatches)}")
        assert len(length_mismatches) == 0, f"Length mismatches: {length_mismatches}"
        print(f"  Total unmodified ghost sites in write log: {len(unmodified_sites)}")
        assert len(unmodified_sites) == 0, f"Unmodified sites: {unmodified_sites}"
        print(f"  Content mismatches in write log: {len(content_mismatches)}")
        assert len(content_mismatches) == 0, f"Content mismatches: {content_mismatches}"

        # C) Verify all write ranges are mutually disjoint
        sorted_spans = sorted([(va, va + len(new), name) for name, va, exp, new in total_write_log])
        overlaps = []
        for i in range(len(sorted_spans) - 1):
            r1, r2 = sorted_spans[i], sorted_spans[i+1]
            if r1[1] > r2[0]:
                overlaps.append((r1[2], r2[2]))
        print(f"  Overlapping site ranges in write log: {len(overlaps)}")
        assert len(overlaps) == 0, f"Overlapping sites: {overlaps}"

        pe_base.close()
        pe_ep.close()
    finally:
        if os.path.isfile(temp_ep):
            try:
                os.remove(temp_ep)
            except Exception:
                pass

    print("\n[ALL GATES PASSED] Acceptance test suite executed with Exit Code 0.")

if __name__ == '__main__':
    main()
