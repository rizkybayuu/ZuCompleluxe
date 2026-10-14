import struct
import os
import sys
import re

def build_mode_hook(orig6, va_flag):
    """Stub called from the entry of FUN_0041a1d0: re-executes the original
    'mov eax,[reg+0x17c]' (Adventure=0 / Gauntlet!=0) and remembers it in va_flag.
    Stack/flags/registers are untouched apart from eax, same as the original."""
    return bytes(orig6) + b'\xa3' + struct.pack('<I', va_flag) + b'\xc3'

def build_gauntlet_colors(va_flag, va_cave, va_back):
    """Replacement for the vanilla 'curve->mNumColors = esi' loop.
    In: eax = curve count, edi = param_2 (level), esi = (unused). Adventure: skip (levels.xml colors kept).
    Gauntlet: tier = [edi+0xa4] (0..3), sublevel = [edi+0xa8] (0-based; Sun God N = sub+1)
      Rabbit 4 / Eagle 6 / Jaguar 8 / Sun God 1-10 -> 10 / Sun God 11+ -> 11"""
    b = bytearray()
    b += b'\x83\x3d' + struct.pack('<I', va_flag) + b'\x00'   # cmp dword [flag], 0
    j_done1 = len(b); b += b'\x74\x00'                        # je .done
    b += b'\x85\xc0'                                          # test eax, eax
    j_done2 = len(b); b += b'\x7e\x00'                        # jle .done
    b += b'\x8b\xb7' + struct.pack('<I', 0xa4)                # mov esi, [edi+0xa4]   (tier)
    b += b'\x83\xfe\x03'                                      # cmp esi, 3
    j_sg = len(b); b += b'\x7d\x00'                           # jge .sungod
    b += b'\x8d\x34\x75' + struct.pack('<I', 4)               # lea esi, [esi*2+4]  -> 4/6/8
    j_st = len(b); b += b'\xeb\x00'                           # jmp .store
    sg = len(b)
    b += b'\x8b\xb7' + struct.pack('<I', 0xa8)                # mov esi, [edi+0xa8]   (sublevel)
    b += b'\x83\xfe\x0a'                                      # cmp esi, 10
    b += b'\xbe' + struct.pack('<I', 10)                       # mov esi, 10 (flags kept)
    j_st2 = len(b); b += b'\x7c\x00'                          # jl .store
    b += b'\xbe' + struct.pack('<I', 11)                       # mov esi, 11
    st = len(b)
    b += b'\x81\xc7' + struct.pack('<I', 0xe4)                # add edi, 0xe4
    lp = len(b)
    b += b'\x89\x37\x83\xc7\x7c\x48'                         # mov [edi],esi; add edi,0x7c; dec eax
    b += bytes([0x75, (lp - (len(b) + 2)) & 0xff])              # jnz .loop
    done = len(b)
    for j, tgt in ((j_done1, done), (j_done2, done), (j_sg, sg), (j_st, st), (j_st2, st)):
        b[j + 1] = tgt - (j + 2)
    b += b'\xe9' + struct.pack('<i', va_back - (va_cave + len(b) + 5))  # jmp back
    return bytes(b)

def build_mod_exe(src_exe, out_exe):
    with open(src_exe, 'rb') as f:
        data = bytearray(f.read())

    image_base = 0x400000
    e_lfanew = struct.unpack_from('<I', data, 0x3c)[0]
    num_sections = struct.unpack_from('<H', data, e_lfanew + 6)[0]
    opt_hdr_size = struct.unpack_from('<H', data, e_lfanew + 20)[0]
    sec_table_offset = e_lfanew + 24 + opt_hdr_size

    def va_to_offset(va):
        rva = va - image_base
        for i in range(num_sections):
            sec = sec_table_offset + i * 40
            vsize, vaddr, raw_size, raw_offset = struct.unpack_from('<IIII', data, sec + 8)
            if vaddr <= rva < vaddr + max(vsize, raw_size):
                return raw_offset + (rva - vaddr)
        return None

    def offset_to_va(off):
        for i in range(num_sections):
            sec = sec_table_offset + i * 40
            vsize, vaddr, raw_size, raw_offset = struct.unpack_from('<IIII', data, sec + 8)
            if raw_offset <= off < raw_offset + raw_size:
                return image_base + vaddr + (off - raw_offset)
        return None

    # Find .zdata section (created by patch_imports.py)
    zdata_vaddr = None
    for i in range(num_sections):
        sec = sec_table_offset + i * 40
        sec_name = data[sec:sec+8].rstrip(b'\x00').decode('latin1', 'ignore')
        if sec_name == '.zdata':
            zdata_vaddr = struct.unpack_from('<I', data, sec + 12)[0]
            break

    if zdata_vaddr is not None:
        # Place data cave at offset 0x800 in .zdata (reserved space well past imports)
        data_cave_va = image_base + zdata_vaddr + 0x800
        print(f"[OK] Data cave relocated to .zdata @0x{data_cave_va:08x}")
        # Keep .rdata strictly read-only (clear WRITE flag if set)
        for i in range(num_sections):
            sec = sec_table_offset + i * 40
            sec_name = data[sec:sec+8].rstrip(b'\x00').decode('latin1', 'ignore')
            if sec_name == '.rdata':
                chars = struct.unpack_from('<I', data, sec + 36)[0]
                chars &= ~0x80000000
                struct.pack_into('<I', data, sec + 36, chars)
                print(f"[OK] .rdata preserved read-only (chars=0x{chars:08x})")
    else:
        # Fallback to .rdata padding if .zdata not present
        data_cave_va = 0x52d940
        print(f"[WARN] .zdata not found - falling back to .rdata padding @0x{data_cave_va:08x}")
        for i in range(num_sections):
            sec = sec_table_offset + i * 40
            sec_name = data[sec:sec+8].rstrip(b'\x00').decode('latin1', 'ignore')
            if sec_name == '.rdata':
                chars = struct.unpack_from('<I', data, sec + 36)[0]
                chars |= 0xC0000000
                struct.pack_into('<I', data, sec + 36, chars)
                print(f"[WARN] .rdata made writable (chars=0x{chars:08x})")

    # Palette values (11 colors)
    # 0: Blue, 1: Yellow, 2: Red, 3: Green, 4: Purple, 5: White
    # 6: Orange, 7: Navy, 8: Cyan, 9: Black, 10: Cream
    rgb11 = [
        0x001980ff, 0x00ffff00, 0x00ff0000, 0x0000ff00, 0x00ff00ff, 0x00ffffff,
        0x00ff8000, 0x00002080, 0x0000ffff, 0x00202020, 0x00fff0be
    ]
    spark11 = [
        0x0080ffff, 0x00ffff40, 0x00ffaaaa, 0x0080ff80, 0x00ff80ff, 0x00ffffff,
        0x00ffc080, 0x004060c0, 0x0080ffff, 0x00606060, 0x00fffae0
    ]
    shadow11 = [
        0x00231679, 0x0060510a, 0x00a00f14, 0x00204422, 0x00561643, 0x00381b22,
        0x00804000, 0x00101040, 0x00006060, 0x00181818, 0x00605030
    ]
    proj11 = [
        0x002d8bff, 0x00ffff00, 0x00ff0000, 0x0000ff00, 0x00ff00ff, 0x00ffffff,
        0x00ffa500, 0x00002080, 0x0000ffff, 0x00303030, 0x00fff0be
    ]

    data_cur_va = data_cave_va

    va_rgb = data_cur_va; data_cur_va += len(rgb11) * 4
    va_spark = data_cur_va; data_cur_va += len(spark11) * 4
    va_shadow = data_cur_va; data_cur_va += len(shadow11) * 4
    va_proj = data_cur_va; data_cur_va += len(proj11) * 4

    # Allocate image arrays (11 * 4 = 44 bytes each)
    va_ball_images = data_cur_va; data_cur_va += 44
    va_accuracy_images = data_cur_va; data_cur_va += 44
    va_backwards_images = data_cur_va; data_cur_va += 44
    va_slow_images = data_cur_va; data_cur_va += 44
    va_bomb_images = data_cur_va; data_cur_va += 44
    va_light_images = data_cur_va; data_cur_va += 44

    # 30 mod image names and target slot pointers
    mod_targets = [
        ("IMAGE_ORANGE_BALL", va_ball_images + 6 * 4),
        ("IMAGE_NAVY_BALL", va_ball_images + 7 * 4),
        ("IMAGE_CYAN_BALL", va_ball_images + 8 * 4),
        ("IMAGE_BLACK_BALL", va_ball_images + 9 * 4),
        ("IMAGE_CREAM_BALL", va_ball_images + 10 * 4),
        ("IMAGE_ORANGE_ACCURACY", va_accuracy_images + 6 * 4),
        ("IMAGE_NAVY_ACCURACY", va_accuracy_images + 7 * 4),
        ("IMAGE_CYAN_ACCURACY", va_accuracy_images + 8 * 4),
        ("IMAGE_BLACK_ACCURACY", va_accuracy_images + 9 * 4),
        ("IMAGE_CREAM_ACCURACY", va_accuracy_images + 10 * 4),
        ("IMAGE_ORANGE_BACKWARDS", va_backwards_images + 6 * 4),
        ("IMAGE_NAVY_BACKWARDS", va_backwards_images + 7 * 4),
        ("IMAGE_CYAN_BACKWARDS", va_backwards_images + 8 * 4),
        ("IMAGE_BLACK_BACKWARDS", va_backwards_images + 9 * 4),
        ("IMAGE_CREAM_BACKWARDS", va_backwards_images + 10 * 4),
        ("IMAGE_ORANGE_SLOW", va_slow_images + 6 * 4),
        ("IMAGE_NAVY_SLOW", va_slow_images + 7 * 4),
        ("IMAGE_CYAN_SLOW", va_slow_images + 8 * 4),
        ("IMAGE_BLACK_SLOW", va_slow_images + 9 * 4),
        ("IMAGE_CREAM_SLOW", va_slow_images + 10 * 4),
        ("IMAGE_ORANGE_BOMB", va_bomb_images + 6 * 4),
        ("IMAGE_NAVY_BOMB", va_bomb_images + 7 * 4),
        ("IMAGE_CYAN_BOMB", va_bomb_images + 8 * 4),
        ("IMAGE_BLACK_BOMB", va_bomb_images + 9 * 4),
        ("IMAGE_CREAM_BOMB", va_bomb_images + 10 * 4),
        ("IMAGE_ORANGE_LIGHT", va_light_images + 6 * 4),
        ("IMAGE_NAVY_LIGHT", va_light_images + 7 * 4),
        ("IMAGE_CYAN_LIGHT", va_light_images + 8 * 4),
        ("IMAGE_BLACK_LIGHT", va_light_images + 9 * 4),
        ("IMAGE_CREAM_LIGHT", va_light_images + 10 * 4),
    ]

    data_cur_va = (data_cur_va + 3) & ~3
    va_gauntlet_flag = data_cur_va; data_cur_va += 4   # 0 = Adventure, !=0 = Gauntlet (set by mode hook)

    va_match_table = data_cur_va
    data_cur_va += len(mod_targets) * 8

    # Strings
    string_vas = []
    for name, slot in mod_targets:
        str_va = data_cur_va
        data_cur_va += len(name) + 1
        string_vas.append((name, str_va, slot))

    # Write data bytes into data cave
    cur_off = va_to_offset(data_cave_va)
    for v in rgb11: struct.pack_into('<I', data, cur_off, v); cur_off += 4
    for v in spark11: struct.pack_into('<I', data, cur_off, v); cur_off += 4
    for v in shadow11: struct.pack_into('<I', data, cur_off, v); cur_off += 4
    for v in proj11: struct.pack_into('<I', data, cur_off, v); cur_off += 4
    for _ in range(6 * 11): struct.pack_into('<I', data, cur_off, 0); cur_off += 4
    struct.pack_into('<I', data, cur_off, 0); cur_off += 4   # va_gauntlet_flag (keeps cur_off in sync with data_cur_va)
    assert cur_off == va_to_offset(va_match_table), "data cave write order out of sync with VA allocation"
    for name, str_va, slot in string_vas:
        struct.pack_into('<II', data, cur_off, str_va, slot)
        cur_off += 8
    for name, str_va, slot in string_vas:
        b_name = name.encode('ascii') + b'\x00'
        data[cur_off:cur_off+len(b_name)] = b_name
        cur_off += len(b_name)

    print(f"[OK] Data cave: {cur_off - va_to_offset(data_cave_va)} bytes written at 0x{data_cave_va:08x}")

    # Replace old palette pointers
    old_rgb = 0x0052e41c
    old_spark = 0x0052e434
    old_shadow = 0x0052e44c
    old_proj = 0x0052e464
    def replace_all_pointers(old_ptr, new_ptr):
        b_old = struct.pack('<I', old_ptr)
        b_new = struct.pack('<I', new_ptr)
        count = 0
        p = 0
        while True:
            idx = data.find(b_old, p)
            if idx == -1: break
            if 0x1000 <= idx < 0xfd000:
                data[idx:idx+4] = b_new
                count += 1
            p = idx + 1
        return count
    replace_all_pointers(old_rgb, va_rgb)
    replace_all_pointers(old_spark, va_spark)
    replace_all_pointers(old_shadow, va_shadow)
    replace_all_pointers(old_proj, va_proj)

    # Patch frog dots indicator divisor to 11
    target_div6 = bytes.fromhex("b8abaaaa2af7ea8bc2c1e81f03d0")
    div_idx = data.find(target_div6)
    if div_idx != -1:
        patch_div11 = bytes.fromhex("8bc29951" "6a0b59" "f7f9" "59" "8bd0" "9090")
        assert len(patch_div11) == len(target_div6)
        data[div_idx:div_idx+14] = patch_div11

    # Code Cave in .text padding (VA 0x4fd900)
    code_cave_va = 0x4fd900
    code_cur_va = code_cave_va

    # --- ROUTINE 1: Tree Walker & Matcher (Extract Mod Images) ---
    va_hook_extract = code_cur_va
    code_extract = bytearray()

    # Hook_ExtractAll(resMgr):
    code_extract.extend([0x55, 0x89, 0xe5, 0x53, 0x56, 0x57])
    # Call vanilla extractor: 0x42ce20(resMgr)
    code_extract.extend([0xff, 0x75, 0x08])
    c_off = len(code_extract)
    rel_vanilla = 0x42ce20 - (va_hook_extract + c_off + 5)
    code_extract.extend([0xe8])
    code_extract.extend(struct.pack('<i', rel_vanilla))
    code_extract.extend([0x83, 0xc4, 0x04]) # add esp, 4

    # Copy vanilla 0..5 globals into our image arrays:
    groups = [
        ([0x547f08, 0x547ed8, 0x547ff8, 0x547e48, 0x547fe4, 0x548098], va_ball_images),
        ([0x547fd0, 0x547e30, 0x547e04, 0x547f3c, 0x547ef4, 0x547fbc], va_accuracy_images),
        ([0x547e14, 0x547e2c, 0x547eac, 0x548018, 0x547e84, 0x547fa8], va_backwards_images),
        ([0x547f98, 0x547fac, 0x54805c, 0x547e24, 0x547f0c, 0x547f20], va_slow_images),
        ([0x547f64, 0x548088, 0x547e74, 0x5480dc, 0x547e9c, 0x547e00], va_bomb_images),
        ([0x547f58, 0x547f48, 0x548004, 0x5480a4, 0x5480d8, 0x547f24], va_light_images),
    ]
    for ptrs, dst_base in groups:
        for idx, g_ptr in enumerate(ptrs):
            code_extract.extend([0x8b, 0x15])
            code_extract.extend(struct.pack('<I', g_ptr))
            code_extract.extend([0x89, 0x15])
            code_extract.extend(struct.pack('<I', dst_base + idx * 4))

    # Now get root of tree from resMgr (passed in [ebp + 8]):
    code_extract.extend([0x8b, 0x45, 0x08]) # mov eax, [ebp + 8]
    code_extract.extend([0x8b, 0x78, 0x08]) # mov edi, [eax + 8] (_Head)
    code_extract.extend([0x8b, 0x77, 0x04]) # mov esi, [edi + 4] (root)
    code_extract.extend([0x57, 0x56])       # push edi; push esi
    walk_call_pos = len(code_extract)
    code_extract.extend([0xe8, 0x00, 0x00, 0x00, 0x00, 0x83, 0xc4, 0x08])
    code_extract.extend([0x5f, 0x5e, 0x5b, 0x5d, 0xc3])

    while len(code_extract) % 4 != 0: code_extract.append(0x90)

    # --- walk(node, head) ---
    walk_entry_pos = len(code_extract)
    walk_rel = walk_entry_pos - (walk_call_pos + 5)
    code_extract[walk_call_pos + 1:walk_call_pos + 5] = struct.pack('<i', walk_rel)

    code_extract.extend([0x53, 0x56, 0x57])
    code_extract.extend([0x8b, 0x74, 0x24, 0x10]) # mov esi, [esp + 0x10] (node)
    code_extract.extend([0x8b, 0x7c, 0x24, 0x14]) # mov edi, [esp + 0x14] (head)
    code_extract.extend([0x39, 0xfe])             # cmp esi, edi
    je_wd1 = len(code_extract); code_extract.extend([0x74, 0x00])
    code_extract.extend([0x80, 0x7e, 0x2d, 0x00]) # cmp byte ptr [esi + 0x2d], 0
    jne_wd2 = len(code_extract); code_extract.extend([0x75, 0x00])

    # walk left: push edi; push [esi + 0]; call walk; add esp, 8
    code_extract.extend([0x57, 0xff, 0x36])
    call_l = len(code_extract)
    code_extract.extend([0xe8])
    code_extract.extend(struct.pack('<i', walk_entry_pos - (call_l + 5)))
    code_extract.extend([0x83, 0xc4, 0x08])

    # process node:
    code_extract.extend([0x8d, 0x46, 0x10])       # lea eax, [esi + 0x10]
    code_extract.extend([0x83, 0x7e, 0x24, 0x10]) # cmp dword ptr [esi + 0x24], 0x10
    jb_inl = len(code_extract); code_extract.extend([0x72, 0x00])
    code_extract.extend([0x8b, 0x00])             # mov eax, [eax]
    code_extract[jb_inl + 1] = len(code_extract) - (jb_inl + 2)

    code_extract.extend([0x8b, 0x56, 0x28, 0x85, 0xd2]) # mov edx, [esi + 0x28]; test edx, edx
    jz_sk1 = len(code_extract); code_extract.extend([0x74, 0x00])
    code_extract.extend([0x8b, 0x52, 0x40, 0x85, 0xd2]) # mov edx, [edx + 0x40]; test edx, edx
    jz_sk2 = len(code_extract); code_extract.extend([0x74, 0x00])

    # push edx; push eax; call match_store; add esp, 8
    code_extract.extend([0x52, 0x50])
    call_match_pos = len(code_extract)
    code_extract.extend([0xe8, 0x00, 0x00, 0x00, 0x00, 0x83, 0xc4, 0x08])

    sk_pos = len(code_extract)
    code_extract[jz_sk1 + 1] = sk_pos - (jz_sk1 + 2)
    code_extract[jz_sk2 + 1] = sk_pos - (jz_sk2 + 2)

    # walk right: push edi; push [esi + 8]; call walk; add esp, 8
    code_extract.extend([0x57, 0xff, 0x76, 0x08])
    call_r = len(code_extract)
    code_extract.extend([0xe8])
    code_extract.extend(struct.pack('<i', walk_entry_pos - (call_r + 5)))
    code_extract.extend([0x83, 0xc4, 0x08])

    wd_pos = len(code_extract)
    code_extract[je_wd1 + 1] = wd_pos - (je_wd1 + 2)
    code_extract[jne_wd2 + 1] = wd_pos - (jne_wd2 + 2)
    code_extract.extend([0x5f, 0x5e, 0x5b, 0xc3])

    while len(code_extract) % 4 != 0: code_extract.append(0x90)

    # --- match_store(char* name, Image* img) ---
    match_entry_pos = len(code_extract)
    match_rel = match_entry_pos - (call_match_pos + 5)
    code_extract[call_match_pos + 1:call_match_pos + 5] = struct.pack('<i', match_rel)

    code_extract.extend([0x53, 0x56, 0x57])
    code_extract.extend([0x8b, 0x74, 0x24, 0x10, 0x8b, 0x5c, 0x24, 0x14]) # esi=name, ebx=img
    code_extract.extend([0xbf])
    code_extract.extend(struct.pack('<I', va_match_table))
    code_extract.extend([0xb9])
    code_extract.extend(struct.pack('<I', len(mod_targets)))

    m_loop_top = len(code_extract)
    code_extract.extend([0x8b, 0x17]) # mov edx, [edi] (target str ptr)
    code_extract.extend([0x8b, 0x74, 0x24, 0x10]) # mov esi, [esp + 0x10] (reload name; AL must NOT alias the pointer)
    sc_top = len(code_extract)
    code_extract.extend([0x8a, 0x06, 0x3a, 0x02]) # mov al, [esi]; cmp al, [edx]
    jne_nxt = len(code_extract); code_extract.extend([0x75, 0x00])
    code_extract.extend([0x84, 0xc0])             # test al, al
    je_fnd = len(code_extract); code_extract.extend([0x74, 0x00])
    code_extract.extend([0x46, 0x42])             # inc esi; inc edx
    sc_rel = sc_top - (len(code_extract) + 2)
    code_extract.extend([0xeb, sc_rel & 0xff])

    fnd_pos = len(code_extract)
    code_extract[je_fnd + 1] = fnd_pos - (je_fnd + 2)
    code_extract.extend([0x8b, 0x57, 0x04, 0x89, 0x1a, 0x5f, 0x5e, 0x5b, 0xc3]) # mov [slot], ebx; ret

    nxt_pos = len(code_extract)
    code_extract[jne_nxt + 1] = nxt_pos - (jne_nxt + 2)
    code_extract.extend([0x83, 0xc7, 0x08, 0x49]) # add edi, 8; dec ecx
    ml_rel = m_loop_top - (len(code_extract) + 2)
    code_extract.extend([0x75, ml_rel & 0xff])
    code_extract.extend([0x5f, 0x5e, 0x5b, 0xc3])

    cur_off = va_to_offset(code_cur_va)
    data[cur_off:cur_off+len(code_extract)] = code_extract
    code_cur_va += len(code_extract)
    while code_cur_va % 16 != 0: code_cur_va += 1

    # --- ROUTINE 2: GetBallImage(int color) ---
    va_get_ball = code_cur_va
    def null_fallback(va_array):
        # test eax,eax; jnz +5; mov eax,[va_array[0]]  (never return NULL)
        return bytes([0x85, 0xc0, 0x75, 0x05, 0xa1]) + struct.pack('<I', va_array)

    def build_getter(va_array):
        b = bytearray()
        b.extend([0x8b, 0x44, 0x24, 0x04]) # mov eax, [esp + 4]
        b.extend([0x83, 0xf8, 0x00])       # cmp eax, 0
        jge1 = len(b); b.extend([0x7d, 0x00])
        b.extend([0x31, 0xc0])             # xor eax, eax
        b[jge1 + 1] = len(b) - (jge1 + 2)
        b.extend([0x83, 0xf8, 0x0a])       # cmp eax, 10
        jle1 = len(b); b.extend([0x7e, 0x00])
        b.extend([0xb8, 0x0a, 0x00, 0x00, 0x00]) # mov eax, 10
        b[jle1 + 1] = len(b) - (jle1 + 2)
        b.extend([0x8b, 0x04, 0x85])       # mov eax, [eax*4 + va_array]
        b.extend(struct.pack('<I', va_array))
        b.extend(null_fallback(va_array))
        b.extend([0xc3])                   # ret
        return b

    code_get_ball = build_getter(va_ball_images)
    cur_off = va_to_offset(code_cur_va)
    data[cur_off:cur_off+len(code_get_ball)] = code_get_ball
    code_cur_va += len(code_get_ball)
    while code_cur_va % 16 != 0: code_cur_va += 1

    # --- ROUTINE 3: GetBombImage(int color) ---
    va_get_bomb = code_cur_va
    code_get_bomb = build_getter(va_bomb_images)
    cur_off = va_to_offset(code_cur_va)
    data[cur_off:cur_off+len(code_get_bomb)] = code_get_bomb
    code_cur_va += len(code_get_bomb)
    while code_cur_va % 16 != 0: code_cur_va += 1

    # --- ROUTINE 4: GetLightImage(int color) ---
    va_get_light = code_cur_va
    code_get_light = build_getter(va_light_images)
    cur_off = va_to_offset(code_cur_va)
    data[cur_off:cur_off+len(code_get_light)] = code_get_light
    code_cur_va += len(code_get_light)
    while code_cur_va % 16 != 0: code_cur_va += 1

    # --- ROUTINE 5: Hook_GetPowerupImage(int color, in ecx: base_id) ---
    va_hook_powerup = code_cur_va
    code_powerup = bytearray()
    code_powerup.extend([0x8b, 0x44, 0x24, 0x04]) # mov eax, [esp + 4]
    code_powerup.extend([0x83, 0xf8, 0x00])       # cmp eax, 0
    jge_p = len(code_powerup); code_powerup.extend([0x7d, 0x00])
    code_powerup.extend([0x31, 0xc0])
    code_powerup[jge_p + 1] = len(code_powerup) - (jge_p + 2)
    code_powerup.extend([0x83, 0xf8, 0x0a])       # cmp eax, 10
    jle_p = len(code_powerup); code_powerup.extend([0x7e, 0x00])
    code_powerup.extend([0xb8, 0x0a, 0x00, 0x00, 0x00])
    code_powerup[jle_p + 1] = len(code_powerup) - (jle_p + 2)

    # cmp ecx, 0x56; je .acc
    code_powerup.extend([0x83, 0xf9, 0x56])
    je_acc = len(code_powerup); code_powerup.extend([0x74, 0x00])
    # cmp ecx, 0x5c; je .bkw
    code_powerup.extend([0x83, 0xf9, 0x5c])
    je_bkw = len(code_powerup); code_powerup.extend([0x74, 0x00])
    # cmp ecx, 0x62; je .slw
    code_powerup.extend([0x83, 0xf9, 0x62])
    je_slw = len(code_powerup); code_powerup.extend([0x74, 0x00])

    # fallback: add eax, ecx; push eax; call 0x42a010; add esp, 4; ret
    code_powerup.extend([0x01, 0xc8, 0x50])
    c_fb = len(code_powerup)
    code_powerup.extend([0xe8])
    code_powerup.extend(struct.pack('<i', 0x42a010 - (va_hook_powerup + c_fb + 5)))
    code_powerup.extend([0x83, 0xc4, 0x04, 0xc3])

    # .acc
    code_powerup[je_acc + 1] = len(code_powerup) - (je_acc + 2)
    code_powerup.extend([0x8b, 0x04, 0x85]); code_powerup.extend(struct.pack('<I', va_accuracy_images))
    code_powerup.extend(null_fallback(va_accuracy_images))
    code_powerup.extend([0xc3])

    # .bkw
    code_powerup[je_bkw + 1] = len(code_powerup) - (je_bkw + 2)
    code_powerup.extend([0x8b, 0x04, 0x85]); code_powerup.extend(struct.pack('<I', va_backwards_images))
    code_powerup.extend(null_fallback(va_backwards_images))
    code_powerup.extend([0xc3])

    # .slw
    code_powerup[je_slw + 1] = len(code_powerup) - (je_slw + 2)
    code_powerup.extend([0x8b, 0x04, 0x85]); code_powerup.extend(struct.pack('<I', va_slow_images))
    code_powerup.extend(null_fallback(va_slow_images))
    code_powerup.extend([0xc3])

    cur_off = va_to_offset(code_cur_va)
    data[cur_off:cur_off+len(code_powerup)] = code_powerup
    code_cur_va += len(code_powerup)

    print(f"[OK] Code cave: {code_cur_va - code_cave_va} bytes written in .text at 0x{code_cave_va:08x}")

    # --- IN-LINE CALL SITES ---

    # 1. Extraction hook in LoadingThread: 0x0042f795
    off_ex = va_to_offset(0x0042f795)
    rel_ex = va_hook_extract - (0x0042f796 + 5)
    data[off_ex] = 0x50
    data[off_ex+1] = 0xe8
    struct.pack_into('<i', data, off_ex+2, rel_ex)

    # 2. Ball image lookup sites (push arg, call va_get_ball, 3x nop):
    # 2a. 0x0040128a (9 bytes): add eax, 0x4d; push eax; call 0x42a010
    off_b1 = va_to_offset(0x0040128a)
    data[off_b1] = 0x50
    data[off_b1+1] = 0xe8
    struct.pack_into('<i', data, off_b1+2, va_get_ball - (0x0040128b + 5))
    data[off_b1+6:off_b1+9] = [0x90, 0x90, 0x90]

    # 2b. 0x004012c9 (9 bytes): add eax, 0x4d; push eax; call 0x42a010
    off_b2 = va_to_offset(0x004012c9)
    data[off_b2] = 0x50
    data[off_b2+1] = 0xe8
    struct.pack_into('<i', data, off_b2+2, va_get_ball - (0x004012ca + 5))
    data[off_b2+6:off_b2+9] = [0x90, 0x90, 0x90]

    # 2c. 0x004035db (10 bytes): add eax, 0x4d; push edi; push eax; call 0x42a010
    off_b3 = va_to_offset(0x004035db)
    data[off_b3] = 0x57
    data[off_b3+1] = 0x50
    data[off_b3+2] = 0xe8
    struct.pack_into('<i', data, off_b3+3, va_get_ball - (0x004035dd + 5))
    data[off_b3+7:off_b3+10] = [0x90, 0x90, 0x90]

    # 2d. 0x00403e43 (10 bytes): add ecx, 0x4d; push edi; push ecx; call 0x42a010
    off_b4 = va_to_offset(0x00403e43)
    data[off_b4] = 0x57
    data[off_b4+1] = 0x51
    data[off_b4+2] = 0xe8
    struct.pack_into('<i', data, off_b4+3, va_get_ball - (0x00403e45 + 5))
    data[off_b4+7:off_b4+10] = [0x90, 0x90, 0x90]

    # 3. Powerups:
    # 3a. Bomb at 0x0040386e (9 bytes): add eax, 0x6a; push eax; call 0x42a010
    off_p1 = va_to_offset(0x0040386e)
    data[off_p1] = 0x50
    data[off_p1+1] = 0xe8
    struct.pack_into('<i', data, off_p1+2, va_get_bomb - (0x0040386f + 5))
    data[off_p1+6:off_p1+9] = [0x90, 0x90, 0x90]

    # 3b. Light at 0x00403990 (9 bytes): add edx, 0x70; push edx; call 0x42a010
    off_p2 = va_to_offset(0x00403990)
    data[off_p2] = 0x52
    data[off_p2+1] = 0xe8
    struct.pack_into('<i', data, off_p2+2, va_get_light - (0x00403991 + 5))
    data[off_p2+6:off_p2+9] = [0x90, 0x90, 0x90]

    # 3c. Accuracy / Backwards / Slow in 0x00403a10 at 0x00403a20 (9 bytes up to 0x403a29)
    off_p3 = va_to_offset(0x00403a20)
    data[off_p3] = 0x57
    data[off_p3+1] = 0x50
    data[off_p3+2] = 0xe8
    struct.pack_into('<i', data, off_p3+3, va_hook_powerup - (0x00403a22 + 5))
    data[off_p3+7:off_p3+9] = [0x90, 0x90]

    # 4. Color progression in FUN_0041a1d0 (Adventure + Gauntlet)
    # Vanilla ends with a loop writing esi (clamped to 6) into every curve's mNumColors.
    #  - Adventure ([this+0x17c]==0): skip the loop -> exact levels.xml colors (4/6/8/10/11).
    #  - Gauntlet: Rabbit 4 / Eagle 6 / Jaguar 8 / Sun God 1-10 = 10 / Sun God 11+ = 11.
    target_loop = bytes.fromhex("85c07e0e81c7e4000000" "8937" "83c77c" "48" "75f8")
    loop_idx = data.find(target_loop)
    unique = loop_idx != -1 and data.count(target_loop) == 1
    if not unique:
        print("[WARN] colors override pattern not found/unique!")
    else:
        fn_lo, fn_hi = va_to_offset(0x0041a1d0), va_to_offset(0x0041a4c0)
        hits = list(re.finditer(rb'\x8b[\x80-\x83\x85-\x87]\x7c\x01\x00\x00\x85\xc0', bytes(data[fn_lo:fn_hi])))
        while code_cur_va % 16 != 0: code_cur_va += 1
        va_mode_hook = code_cur_va
        va_gauntlet_cave = va_mode_hook + 16
        cave_len = 16 + len(build_gauntlet_colors(va_gauntlet_flag, 0, 0)) + 16
        cave_off = va_to_offset(va_mode_hook)
        cave_free = all(x in (0x00, 0xcc) for x in data[cave_off:cave_off + cave_len])
        loop_va = offset_to_va(loop_idx)

        if not hits or not cave_free:
            # fallback: old behaviour (Adventure only) so the build never gets worse
            data[loop_idx + 2] = 0xeb   # jle -> jmp
            print("[WARN] Gauntlet mode hook site not found / code cave not free -> Adventure-only colors")
        else:
            hit = hits[0]
            hook_off = fn_lo + hit.start()
            hook_va = offset_to_va(hook_off)
            if len(hits) > 1:
                print(f"[WARN] {len(hits)} candidate mode-test sites in FUN_0041a1d0, using the first (0x{hook_va:08x})")
            orig6 = bytes(data[hook_off:hook_off + 6])

            stub = build_mode_hook(orig6, va_gauntlet_flag)
            data[cave_off:cave_off + len(stub)] = stub
            cv = build_gauntlet_colors(va_gauntlet_flag, va_gauntlet_cave, loop_va + len(target_loop))
            data[cave_off + 16:cave_off + 16 + len(cv)] = cv
            code_cur_va = va_gauntlet_cave + len(cv)

            # call-site 1: mode test at function entry (6 bytes -> call stub + nop)
            data[hook_off] = 0xe8
            struct.pack_into('<i', data, hook_off + 1, va_mode_hook - (hook_va + 5))
            data[hook_off + 5] = 0x90
            # call-site 2: replace the vanilla colors loop with a jmp into the cave
            data[loop_idx] = 0xe9
            struct.pack_into('<i', data, loop_idx + 1, va_gauntlet_cave - (loop_va + 5))
            data[loop_idx + 5:loop_idx + len(target_loop)] = b'\x90' * (len(target_loop) - 5)
            print(f"[OK] Mode hook @0x{hook_va:08x}, colors loop @0x{loop_va:08x} -> cave 0x{va_gauntlet_cave:08x}")
            print("[OK] Colors: Adventure = levels.xml; Gauntlet = 4/6/8/10/11")

    # Write output
    out_dir = os.path.dirname(out_exe)
    if out_dir and not os.path.exists(out_dir):
        os.makedirs(out_dir, exist_ok=True)

    with open(out_exe, 'wb') as f:
        f.write(data)

    print(f"[SUCCESS] Built {out_exe}")

if __name__ == '__main__':
    base_dir = os.path.normpath(os.path.join(os.path.dirname(__file__), ".."))
    default_src = os.path.normpath(os.path.join(base_dir, "base", "Zuma.exe"))
    default_dst = os.path.normpath(os.path.join(base_dir, "binary", "Zuma.exe"))
    src = sys.argv[1] if len(sys.argv) > 1 else default_src
    dst = sys.argv[2] if len(sys.argv) > 2 else default_dst
    build_mod_exe(src, dst)
