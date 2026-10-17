import os
import sys
import json
import re
import shutil
import numpy as np
from PIL import Image

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
TABLES_PATH = os.path.join(SCRIPT_DIR, 'color_tables.json')

def load_tables():
    if os.path.exists(TABLES_PATH):
        with open(TABLES_PATH, 'r', encoding='utf-8') as f:
            return json.load(f)
    return {}

def get_backup_path(zuma_dir, filename):
    bak_dir = os.path.join(zuma_dir, 'modules', 'bak')
    os.makedirs(bak_dir, exist_ok=True)
    return os.path.join(bak_dir, filename)

def migrate_legacy_backup(legacy_bak_path, new_bak_path):
    if os.path.exists(legacy_bak_path):
        if not os.path.exists(new_bak_path):
            shutil.move(legacy_bak_path, new_bak_path)
            print(f"  [BACKUP] Migrated {os.path.basename(legacy_bak_path)} -> modules/bak/{os.path.basename(new_bak_path)}")
        else:
            try:
                os.remove(legacy_bak_path)
            except Exception:
                pass

def transform_fallback_affine(rgb_arr, dst_color):
    # Dynamic affine fallback if a color is not in table
    r, g, b = rgb_arr[..., 0].astype(float), rgb_arr[..., 1].astype(float), rgb_arr[..., 2].astype(float)
    if dst_color == 'Orange':
        ro = np.clip(0.9202 * r + 1.0647 * g + 0.5275 * b, 0, 255)
        go = np.clip(0.7240 * g, 0, 255)
        bo = np.clip(0.5802 * r, 0, 255)
    elif dst_color == 'Navy':
        ro = np.clip(0.1927 * r - 0.1730 * g + 0.2830 * b - 0.0965, 0, 255)
        go = np.clip(0.8909 * r - 0.8568 * g + 1.4533 * b - 19.8374, 0, 255)
        bo = np.clip(1.2832 * r - 1.1449 * g + 1.2608 * b + 2.0065, 0, 255)
    elif dst_color == 'Cyan':
        ro = np.clip(0.9250 * g, 0, 255)
        go = np.clip(0.8937 * r, 0, 255)
        bo = np.clip(1.1964 * r - 0.1120 * g - 0.0697 * b, 0, 255)
    elif dst_color == 'Black':
        gray = np.clip(1.85 * r - 0.15 * g - 0.65 * b, 0, 255)
        ro, go, bo = gray, gray, gray
    elif dst_color == 'Cream':
        ro = np.clip(1.8323 * r - 0.8496 * g + 0.0252 * b - 3.4022, 0, 255)
        go = np.clip(2.8938 * r - 1.9396 * g + 0.0678 * b - 6.0122, 0, 255)
        bo = np.clip(0.7056 * r + 0.3436 * g - 0.3086 * b + 0.9749, 0, 255)
    else:
        ro, go, bo = r, g, b
    return np.stack([ro, go, bo], axis=-1).astype(np.uint8)

def patch_images(zuma_dir, tables):
    img_dir = os.path.join(zuma_dir, 'images')
    if not os.path.isdir(img_dir):
        print(f"[WARN] Images directory not found: {img_dir}")
        return

    pairs = [
        ('Blue', 'Orange'),
        ('Yellow', 'Navy'),
        ('Red', 'Cyan'),
        ('Green', 'Black'),
        ('White', 'Cream')
    ]
    types = ['Accuracy', 'Backwards', 'Ball', 'Bomb', 'Light', 'Slow']

    print(f"[ASSET] Patching extra color images into: {img_dir}")
    
    # 1. Process 30 extra color files
    for src_col, dst_col in pairs:
        for t in types:
            src_name = f'ba{t}{src_col}.gif'
            dst_name = f'ba{t}{dst_col}.gif'
            src_path = os.path.join(img_dir, src_name)
            dst_path = os.path.join(img_dir, dst_name)
            
            if not os.path.exists(src_path):
                continue
                
            im_s = Image.open(src_path)
            w, h = im_s.size  # Dynamic XY dimension
            bg_idx = np.array(im_s)[0, 0]
            
            table_key = f'ba{t}_{src_col}_to_{dst_col}'
            lut = tables.get(table_key, {})
            
            pal_s = np.array(im_s.getpalette()).reshape(-1, 3)
            new_pal = pal_s.copy()
            
            for idx in range(len(pal_s)):
                sk = f"{pal_s[idx, 0]},{pal_s[idx, 1]},{pal_s[idx, 2]}"
                if sk in lut:
                    new_pal[idx] = lut[sk]
                else:
                    # Dynamic fallback
                    single_rgb = pal_s[idx:idx+1, :]
                    new_pal[idx] = transform_fallback_affine(single_rgb, dst_col)[0]
                    
            im_gen = im_s.copy()
            im_gen.putpalette(new_pal.flatten().tolist())
            # Save preserving background transparency index
            trans_val = im_s.info.get('transparency')
            if trans_val is None:
                trans_val = int(bg_idx)
            im_gen.save(dst_path, format='GIF', transparency=trans_val)
            print(f"  [OK] {dst_name} ({w}x{h})")

    # 2. Process baDotz.gif (Dynamic XY)
    dotz_path = os.path.join(img_dir, 'baDotz.gif')
    bak_dotz = get_backup_path(zuma_dir, 'baDotz.gif')
    migrate_legacy_backup(dotz_path + '.bak', bak_dotz)

    if os.path.exists(dotz_path):
        im_dotz = Image.open(dotz_path).convert('RGBA')
        w, h = im_dotz.size
        # Dynamic dot calculation: clean dotz has 6 dots
        # If already 11 dots (165px), do not duplicate again!
        if w % 11 == 0 and w // 11 == h:
            print("  [SKIP] baDotz.gif already extended (11 dots).")
        else:
            w_dot = w // 6  # Dynamic dot width
            arr_c = np.array(im_dotz)
            
            dot_map_keys = [
                (0, 'baDotz_Dot1_to_Dot7_Orange', 'Orange'),
                (1, 'baDotz_Dot2_to_Dot8_Navy', 'Navy'),
                (2, 'baDotz_Dot3_to_Dot9_Cyan', 'Cyan'),
                (3, 'baDotz_Dot4_to_Dot10_Black', 'Black'),
                (5, 'baDotz_Dot6_to_Dot11_Cream', 'Cream')
            ]
            
            new_dots = []
            for s_idx, tbl_key, dst_col in dot_map_keys:
                s_slice = arr_c[:, s_idx*w_dot : (s_idx+1)*w_dot, :3]
                lut = tables.get(tbl_key, {})
                out_dot = np.zeros_like(s_slice)
                for y in range(h):
                    for x in range(w_dot):
                        st = s_slice[y, x]
                        sk = f"{st[0]},{st[1]},{st[2]}"
                        if sk in lut:
                            out_dot[y, x] = lut[sk]
                        else:
                            out_dot[y, x] = transform_fallback_affine(st[None, :], dst_col)[0]
                new_dots.append(out_dot)
                
            dotz_new_rgb = np.hstack([arr_c[:, :6*w_dot, :3]] + new_dots)
            dotz_new_rgba = np.dstack([dotz_new_rgb, np.full((h, w_dot * 11), 255, dtype=np.uint8)])
            
            # Backup original
            if not os.path.exists(bak_dotz):
                shutil.copyfile(dotz_path, bak_dotz)
                
            out_im = Image.fromarray(dotz_new_rgba, mode='RGBA')
            out_gif = out_im.convert('P', palette=Image.ADAPTIVE, colors=256)
            out_gif.save(dotz_path, format='GIF')
            print(f"  [OK] baDotz.gif extended ({w}x{h} -> {w_dot*11}x{h})")


def patch_resources_file(zuma_dir):
    p_res = os.path.join(zuma_dir, 'properties', 'resources.xml')
    if not os.path.isfile(p_res):
        print(f"[WARN] resources.xml not found at: {p_res}")
        return
        
    bak_res = get_backup_path(zuma_dir, 'resources.xml')
    migrate_legacy_backup(p_res + '.bak', bak_res)

    with open(p_res, 'r', encoding='utf-8', errors='ignore') as f:
        orig_text = f.read()

    text = orig_text
    changed = False

    # 1. Update WHITE_BALL and insert new balls if not present
    if not ('ORANGE_BALL' in text and 'CREAM_BALL' in text):
        new_balls = (
            '<Image id="WHITE_BALL"\t\t\t\t\t\tpath="baBallWhite" alphagrid="_ballalpha" rows=50 />\n'
            '<Image id="ORANGE_BALL"\t\t\t\t\t\tpath="baBallOrange" alphagrid="_ballalpha" rows=47 />\n'
            '<Image id="NAVY_BALL"\t\t\t\t\t\tpath="baBallNavy" alphagrid="_ballalpha" rows=50 />\n'
            '<Image id="CYAN_BALL"\t\t\t\t\t\tpath="baBallCyan" alphagrid="_ballalpha" rows=50 />\n'
            '<Image id="BLACK_BALL"\t\t\t\t\t\tpath="baBallBlack" alphagrid="_ballalpha" rows=50 />\n'
            '<Image id="CREAM_BALL"\t\t\t\t\t\tpath="baBallCream" alphagrid="_ballalpha" rows=50 alias="BALL_END" />'
        )
        text = re.sub(r'<Image\s+id="WHITE_BALL"[^>]*alias="BALL_END"[^>]*/>', new_balls, text)
        text = re.sub(r'(<Image\s+id="NEXT_BALL"[^>]*cols=)6([^>]*/>)', r'\g<1>11\g<2>', text)
        
        # Insert powerups
        sections = [
            ('WHITE_ACCURACY', 'ACCURACY', 'baAccuracy', '_ballalpha'),
            ('WHITE_BACKWARDS', 'BACKWARDS', 'baBackwards', '_ballalpha'),
            ('WHITE_SLOW', 'SLOW', 'baSlow', '_ballalpha'),
            ('WHITE_BOMB', 'BOMB', 'baBomb', '_baBomb'),
            ('WHITE_LIGHT', 'LIGHT', 'baLight', '_baLight')
        ]
        colors = ['ORANGE', 'NAVY', 'CYAN', 'BLACK', 'CREAM']
        
        for anchor, type_name, path_prefix, alpha_name in sections:
            inserted = ['\\g<0>']
            for col in colors:
                line = f'<Image id="{col}_{type_name}"\t\t\t\t\tpath="{path_prefix}{col.capitalize()}" alphaimage="{alpha_name}" />'
                inserted.append(line)
            pattern = rf'<Image\s+id="{anchor}"[^>]*/>'
            text = re.sub(pattern, '\n'.join(inserted), text)
        changed = True

    # 2. Register DIALOG_BUTTON_LOCKED under Register Resources
    if 'DIALOG_BUTTON_LOCKED' not in text:
        def insert_locked_button(m):
            return m.group(0) + '\n<Image id="DIALOG_BUTTON_LOCKED"\t\tpath="DialogButtonLocked" />'
        new_text = re.sub(r'<Image\s+id="DIALOG_BUTTON"\s+path="Dialogbutton"\s*/>', insert_locked_button, text)
        if new_text != text:
            text = new_text
            changed = True

    # 3. Register ADVTEMPLE5 and ADVDOOR5 under AdventureScreen
    if 'ADVTEMPLE5' not in text:
        def insert_temple5(m):
            return m.group(0) + '\n<Image id="ADVTEMPLE5"\t\t\t\t\tpath="advtemple5" />'
        new_text = re.sub(r'<Image\s+id="ADVTEMPLE4"[^>]*/>', insert_temple5, text)
        if new_text != text:
            text = new_text
            changed = True

    if 'ADVDOOR5' not in text:
        def insert_door5(m):
            return m.group(0) + '\n<Image id="ADVDOOR5"\t\t\t\t\tpath="advdoor5" cols="3" />'
        new_text = re.sub(r'<Image\s+id="ADVDOOR4C"[^>]*/>', insert_door5, text)
        if new_text != text:
            text = new_text
            changed = True

    if changed:
        if not os.path.exists(bak_res):
            with open(bak_res, 'w', encoding='utf-8') as f:
                f.write(orig_text)
        with open(p_res, 'w', encoding='utf-8') as f:
            f.write(text)
        print("  [OK] resources.xml patched successfully.")
    else:
        print("  [SKIP] resources.xml already up to date.")


def patch_levels_file(zuma_dir):
    p_lvl = os.path.join(zuma_dir, 'levels', 'levels.xml')
    if not os.path.isfile(p_lvl):
        print(f"[WARN] levels.xml not found at: {p_lvl}")
        return
        
    bak_lvl = get_backup_path(zuma_dir, 'levels.xml')
    migrate_legacy_backup(p_lvl + '.bak', bak_lvl)

    with open(p_lvl, 'r', encoding='utf-8', errors='ignore') as f:
        text = f.read()
        
    sp_match = re.search(r'<StageProgression\s+([^>]+)/>', text, re.DOTALL)
    if not sp_match:
        print("[WARN] <StageProgression /> block not found in levels.xml")
        return
        
    # Backup
    if not os.path.exists(bak_lvl):
        with open(bak_lvl, 'w', encoding='utf-8') as f:
            f.write(text)
            
    print(f"[XML] Patching levels.xml: {p_lvl}")
    sp_body = sp_match.group(1)
    target_colors = {}
    
    for s_num in range(1, 14):
        m = re.search(rf'diffi{s_num}\s*=\s*"([^"]+)"', sp_body)
        if m:
            sids = [s.strip() for s in m.group(1).split(',')]
            if 1 <= s_num <= 3:
                c_val = 4
            elif 4 <= s_num <= 6:
                c_val = 6
            elif 7 <= s_num <= 9:
                c_val = 8
            elif 10 <= s_num <= 12:
                c_val = 10
            elif s_num == 13:
                c_val = 11
            for sid in sids:
                target_colors[sid] = c_val

    def replace_setting(match):
        full_line = match.group(0)
        sid = match.group(1)
        if sid in target_colors:
            req_c = target_colors[sid]
            if re.search(r'colors="\d+"', full_line):
                return re.sub(r'colors="\d+"', f'colors="{req_c}"', full_line)
            else:
                return re.sub(r'\s*/>', f' colors="{req_c}"/>', full_line)
        return full_line

    new_text = re.sub(r'<Settings\s+id="([^"]+)"[^>]*/>', replace_setting, text)
    with open(p_lvl, 'w', encoding='utf-8') as f:
        f.write(new_text)
    print(f"  [OK] levels.xml patched successfully ({len(target_colors)} stage levels updated).")


def patch_dialog_button(zuma_dir, tables):
    img_dir = os.path.join(zuma_dir, 'images')
    if not os.path.isdir(img_dir):
        return

    jpg_path = os.path.join(img_dir, 'DialogButton.jpg')
    gif_path = os.path.join(img_dir, '_Dialogbutton.gif')
    locked_jpg = os.path.join(img_dir, 'DialogButtonLocked.jpg')
    locked_gif = os.path.join(img_dir, '_Dialogbuttonlocked.gif')

    # 1. Restore vanilla DialogButton.jpg and _Dialogbutton.gif if .bak exists
    bak_jpg = jpg_path + '.bak'
    if os.path.exists(bak_jpg):
        shutil.copyfile(bak_jpg, jpg_path)
        os.remove(bak_jpg)
        print("  [RESTORE] Restored vanilla DialogButton.jpg from backup.")

    bak_gif = gif_path + '.bak'
    if os.path.exists(bak_gif):
        shutil.copyfile(bak_gif, gif_path)
        os.remove(bak_gif)
        print("  [RESTORE] Restored vanilla _Dialogbutton.gif from backup.")

    # 2. Ensure DialogButtonLocked.jpg exists (using LUT / affine tone adjustment)
    if not os.path.exists(locked_jpg) and os.path.exists(jpg_path):
        print(f"  [GEN] Generating {locked_jpg} via tone adjustment LUT...")
        im_src = Image.open(jpg_path).convert('RGB')
        arr_s = np.array(im_src)
        h, w, _ = arr_s.shape
        lut = tables.get('DialogButton_to_Locked', {})
        arr_out = np.zeros_like(arr_s)

        for y in range(h):
            for x in range(w):
                sk = f"{arr_s[y, x, 0]},{arr_s[y, x, 1]},{arr_s[y, x, 2]}"
                if sk in lut:
                    g = lut[sk]
                else:
                    r, g_val, b = float(arr_s[y, x, 0]), float(arr_s[y, x, 1]), float(arr_s[y, x, 2])
                    g = int(np.clip(0.2982 * r + 0.7296 * g_val + 0.0104 * b + 2.6247, 0, 255))
                arr_out[y, x] = [g, g, g]

        out_im = Image.fromarray(arr_out, mode='RGB')
        out_im.save(locked_jpg, format='JPEG', quality=95)
        print(f"  [OK] DialogButtonLocked.jpg generated ({w}x{h}).")
    elif os.path.exists(locked_jpg):
        print(f"  [SKIP] DialogButtonLocked.jpg already exists.")

    # 3. Ensure _Dialogbuttonlocked.gif exists (copied from _Dialogbutton.gif)
    if not os.path.exists(locked_gif) and os.path.exists(gif_path):
        shutil.copyfile(gif_path, locked_gif)
        print(f"  [OK] _Dialogbuttonlocked.gif created from {gif_path}.")
    elif os.path.exists(locked_gif):
        print(f"  [SKIP] _Dialogbuttonlocked.gif already exists.")


def patch_temple5_media(zuma_dir):
    src_media = os.path.join(SCRIPT_DIR, '..', 'assets', 'media')
    if not os.path.isdir(src_media):
        return
    img_dir = os.path.join(zuma_dir, 'images')
    if not os.path.isdir(img_dir):
        return

    print(f"[ASSET] Patching Secret Temple 5 & Door 5 media into: {img_dir}")

    # 1. advtemple5.jpg and _advtemple5.gif
    t5_jpg = os.path.join(src_media, 'advtemple5.jpg')
    t5_gif = os.path.join(src_media, '_advtemple5.gif')
    if os.path.exists(t5_jpg):
        shutil.copyfile(t5_jpg, os.path.join(img_dir, 'advtemple5.jpg'))
        print("  [OK] Copied advtemple5.jpg to images/")
    if os.path.exists(t5_gif):
        shutil.copyfile(t5_gif, os.path.join(img_dir, '_advtemple5.gif'))
        print("  [OK] Copied _advtemple5.gif to images/")

    # 2. advdoor5.jpg (normalized to 192x50 with cols=3)
    d5_jpg = os.path.join(src_media, 'advdoor5.jpg')
    dst_d5 = os.path.join(img_dir, 'advdoor5.jpg')
    if os.path.exists(d5_jpg):
        im = Image.open(d5_jpg)
        if im.width != 192 or im.height != 50:
            im = im.crop((0, 0, 192, 50))
            im.save(dst_d5, format='JPEG', quality=95)
            print("  [OK] Normalized and saved advdoor5.jpg (192x50) to images/")
        else:
            shutil.copyfile(d5_jpg, dst_d5)
            print("  [OK] Copied advdoor5.jpg to images/")


if __name__ == '__main__':
    if len(sys.argv) < 2:
        print("Usage: patch_assets.py <zuma_directory>")
        sys.exit(1)
        
    z_dir = os.path.abspath(sys.argv[1])
    if not os.path.isdir(z_dir):
        print(f"[ERROR] Directory does not exist: {z_dir}")
        sys.exit(1)
        
    tbls = load_tables()
    patch_resources_file(z_dir)
    patch_levels_file(z_dir)
    patch_images(z_dir, tbls)
    patch_dialog_button(z_dir, tbls)
    patch_temple5_media(z_dir)
    print("[DONE] Assets and XML patched successfully.")

