#include "zc_asset_patcher.h"
#include "zc_resource.h"
#include "zc_image_scaler.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool create_dir_if_missing(const char *path) {
    char tmp[MAX_PATH];
    strncpy(tmp, path, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';
    for (char *p = tmp + 1; *p; ++p) {
        if (*p == '\\' || *p == '/') {
            char c = *p;
            *p = '\0';
            CreateDirectoryA(tmp, NULL);
            *p = c;
        }
    }
    CreateDirectoryA(tmp, NULL);
    return (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES);
}

static bool get_gif_dimensions(const char *filepath, int *out_w, int *out_h) {
    if (!filepath) return false;
    FILE *f = fopen(filepath, "rb");
    if (!f) return false;
    unsigned char buf[10];
    if (fread(buf, 1, 10, f) == 10 && memcmp(buf, "GIF", 3) == 0) {
        if (out_w) *out_w = buf[6] | (buf[7] << 8);
        if (out_h) *out_h = buf[8] | (buf[9] << 8);
        fclose(f);
        return true;
    }
    fclose(f);
    return false;
}

static int detect_dynamic_ball_rows(const char *img_dir, const char *ball_path, const char *alphagrid_name, int fallback_rows) {
    if (!img_dir || !ball_path) return fallback_rows;
    char ball_file[MAX_PATH], alpha_file[MAX_PATH];
    snprintf(ball_file, sizeof(ball_file), "%s\\%s.gif", img_dir, ball_path);
    snprintf(alpha_file, sizeof(alpha_file), "%s\\%s.gif", img_dir, alphagrid_name ? alphagrid_name : "_ballalpha");

    int bw = 0, bh = 0, aw = 0, ah = 0;
    if (!get_gif_dimensions(ball_file, &bw, &bh) || bw <= 0 || bh <= 0) {
        return fallback_rows;
    }

    int frame_h = bw;
    if (alphagrid_name && get_gif_dimensions(alpha_file, &aw, &ah) && ah > 0) {
        frame_h = ah;
    }

    if (frame_h > 0 && bh >= frame_h) {
        return bh / frame_h;
    }
    return fallback_rows;
}

/* Helper to insert a block after target pattern in an expanding string buffer */
static char *insert_after_tag(const char *src, const char *target_needle, const char *insert_block) {
    if (!src || !target_needle || !insert_block) return NULL;
    const char *pos = strstr(src, target_needle);
    if (!pos) {
        /* If needle not found, return duplicate of src */
        return strdup(src);
    }
    const char *tag_end = strstr(pos, "/>");
    if (!tag_end) tag_end = pos + strlen(target_needle);
    else tag_end += 2; /* Skip past '/>' */

    size_t prefix_len = tag_end - src;
    size_t ins_len = strlen(insert_block);
    size_t suffix_len = strlen(tag_end);

    char *out = (char *)malloc(prefix_len + ins_len + suffix_len + 1);
    if (!out) return NULL;

    memcpy(out, src, prefix_len);
    memcpy(out + prefix_len, insert_block, ins_len);
    memcpy(out + prefix_len + ins_len, tag_end, suffix_len);
    out[prefix_len + ins_len + suffix_len] = '\0';

    return out;
}

bool zc_asset_patch_xml_and_media(
    const char *target_zuma_dir,
    bool is_lite,
    bool official_spheres,
    const bool *comp_checked,
    zc_log_fn logger
) {
    if (!target_zuma_dir) return false;

    char prop_dir[MAX_PATH];
    char img_dir[MAX_PATH];
    snprintf(prop_dir, sizeof(prop_dir), "%s\\properties", target_zuma_dir);
    snprintf(img_dir, sizeof(img_dir), "%s\\images", target_zuma_dir);
    create_dir_if_missing(prop_dir);
    create_dir_if_missing(img_dir);

    /* 1. Extract all embedded media, balls, powerups, and layout.xml */
    zc_resource_extract_assets(target_zuma_dir, is_lite, official_spheres, comp_checked, logger);

    /* 2. Procedurally generate derived visual assets via pure mathematical calculation */
    zc_generate_dialog_button_locked(target_zuma_dir, logger);
    zc_generate_advtemple5_tut(target_zuma_dir, logger);
    if (!is_lite) {
        zc_generate_badotz_extra(target_zuma_dir, logger);
        zc_generate_powerups(target_zuma_dir, comp_checked, logger);
    }

    /* If resources_extra is not checked, skip generating it */
    if (comp_checked && !comp_checked[13 /* ZC_COMP_PROP_EXTRA_RES */]) {
        return true;
    }

    /* 3. Read vanilla resources.xml */
    char res_xml_path[MAX_PATH];
    snprintf(res_xml_path, sizeof(res_xml_path), "%s\\resources.xml", prop_dir);
    FILE *f_in = fopen(res_xml_path, "rb");
    if (!f_in) {
        if (logger) logger("  [ERROR] properties\\resources.xml not found!");
        return false;
    }
    fseek(f_in, 0, SEEK_END);
    long xml_sz = ftell(f_in);
    fseek(f_in, 0, SEEK_SET);

    char *cur_xml = (char *)malloc(xml_sz + 1);
    if (!cur_xml) {
        fclose(f_in);
        return false;
    }
    fread(cur_xml, 1, xml_sz, f_in);
    cur_xml[xml_sz] = '\0';
    fclose(f_in);

    /* 4. Common Tag Injections for Both Full & Lite */
    /* Clean cols=2 to cols="2" */
    char *c2 = strstr(cur_xml, "cols=2");
    if (c2) {
        size_t offset = c2 - cur_xml;
        char *nb = (char *)malloc(xml_sz + 4);
        if (nb) {
            memcpy(nb, cur_xml, offset);
            memcpy(nb + offset, "cols=\"2\"", 8);
            strcpy(nb + offset + 8, cur_xml + offset + 6);
            free(cur_xml);
            cur_xml = nb;
        }
    }

    /* DIALOG_BUTTON_LOCKED */
    if (!strstr(cur_xml, "DIALOG_BUTTON_LOCKED")) {
        char *next = insert_after_tag(cur_xml, "id=\"DIALOG_BUTTON\"", "\r\n<Image id=\"DIALOG_BUTTON_LOCKED\"\t\tpath=\"DialogButtonLocked\" />");
        if (next) { free(cur_xml); cur_xml = next; }
    }

    /* ADVTEMPLE5 & ADVDOOR5 */
    if (!strstr(cur_xml, "ADVTEMPLE5")) {
        char *next = insert_after_tag(cur_xml, "id=\"ADVTEMPLE4\"", "\r\n<Image id=\"ADVTEMPLE5\"\t\t\t\t\tpath=\"advtemple5\" alphaimage=\"_advtemple5\" />");
        if (next) { free(cur_xml); cur_xml = next; }
    }
    if (!strstr(cur_xml, "ADVDOOR5")) {
        char *next = insert_after_tag(cur_xml, "id=\"ADVDOOR4C\"", "\r\n<Image id=\"ADVDOOR5\"\t\t\t\t\tpath=\"advdoor5\" cols=\"3\" />");
        if (next) { free(cur_xml); cur_xml = next; }
    }

    /* DEV Media & Stage 13 Preview */
    if (!strstr(cur_xml, "HELP_FRONT_DEV")) {
        const char *dev_tags =
            "\r\n<Image id=\"HELP_FRONT_DEV\"\t\t\t\t\tpath=\"helpfront_dev\" />\r\n"
            "<Image id=\"HELP_BACK_DEV\"\t\t\t\t\tpath=\"helpback_dev\" />\r\n"
            "<Image id=\"TUT_MOUSE_M\"\t\t\t\t\t\tpath=\"tut_mouse_m\" cols=\"2\" />\r\n"
            "<Image id=\"TUT_TEMPLE5\"\t\t\t\t\tpath=\"advtemple5_tut\" />";
        char *next = insert_after_tag(cur_xml, "id=\"HELP_BACK\"", dev_tags);
        if (next) { free(cur_xml); cur_xml = next; }
    }

    /* 5. Full Edition Specific: Dynamic 12 balls, 12 dots, and 30 powerup tags */
    if (!is_lite) {
        /* Inject 12-ball definitions dynamically replacing vanilla WHITE_BALL */
        char *p_white = strstr(cur_xml, "<Image id=\"WHITE_BALL\"");
        if (p_white) {
            char *p_after_white = strstr(p_white, "/>");
            if (p_after_white) p_after_white += 2;
            else p_after_white = p_white + strlen("<Image id=\"WHITE_BALL\"");

            /* Parse vanilla WHITE_BALL attributes */
            char white_path[64] = "baBallWhite";
            char white_alpha[64] = "_ballalpha";
            int white_rows = 50;

            char tag_buf[512];
            size_t tag_sz = p_after_white - p_white;
            if (tag_sz >= sizeof(tag_buf)) tag_sz = sizeof(tag_buf) - 1;
            strncpy(tag_buf, p_white, tag_sz);
            tag_buf[tag_sz] = '\0';

            char *p = strstr(tag_buf, "path=");
            if (p) {
                if (p[5] == '"') sscanf(p + 6, "%63[^\"]", white_path);
                else sscanf(p + 5, "%63s", white_path);
            }
            p = strstr(tag_buf, "alphagrid=");
            if (p) {
                if (p[10] == '"') sscanf(p + 11, "%63[^\"]", white_alpha);
                else sscanf(p + 10, "%63s", white_alpha);
            }
            p = strstr(tag_buf, "rows=");
            if (p) {
                if (p[5] == '"') white_rows = atoi(p + 6);
                else white_rows = atoi(p + 5);
            }

            /* Dynamically compute row counts from actual images in img_dir */
            int rows_orange = detect_dynamic_ball_rows(img_dir, "baBallOrange", white_alpha, white_rows);
            int rows_navy   = detect_dynamic_ball_rows(img_dir, "baBallNavy",   white_alpha, white_rows);
            int rows_cyan   = detect_dynamic_ball_rows(img_dir, "baBallCyan",   white_alpha, white_rows);
            int rows_black  = detect_dynamic_ball_rows(img_dir, "baBallBlack",  white_alpha, white_rows);
            int rows_cream  = detect_dynamic_ball_rows(img_dir, "baBallCream",  white_alpha, white_rows);
            int rows_brown  = detect_dynamic_ball_rows(img_dir, "baBallBrown",  white_alpha, white_rows);

            char extra_balls[1280];
            snprintf(extra_balls, sizeof(extra_balls),
                "<Image id=\"WHITE_BALL\"\t\t\t\t\t\tpath=\"%s\" alphagrid=\"%s\" rows=%d />\r\n"
                "<Image id=\"ORANGE_BALL\"\t\t\t\t\t\tpath=\"baBallOrange\" alphagrid=\"%s\" rows=%d />\r\n"
                "<Image id=\"NAVY_BALL\"\t\t\t\t\t\tpath=\"baBallNavy\" alphagrid=\"%s\" rows=%d />\r\n"
                "<Image id=\"CYAN_BALL\"\t\t\t\t\t\tpath=\"baBallCyan\" alphagrid=\"%s\" rows=%d />\r\n"
                "<Image id=\"BLACK_BALL\"\t\t\t\t\t\tpath=\"baBallBlack\" alphagrid=\"%s\" rows=%d />\r\n"
                "<Image id=\"CREAM_BALL\"\t\t\t\t\t\tpath=\"baBallCream\" alphagrid=\"%s\" rows=%d />\r\n"
                "<Image id=\"BROWN_BALL\"\t\t\t\t\t\tpath=\"baBallBrown\" alphagrid=\"%s\" rows=%d alias=\"BALL_END\" />",
                white_path, white_alpha, white_rows,
                white_alpha, rows_orange,
                white_alpha, rows_navy,
                white_alpha, rows_cyan,
                white_alpha, rows_black,
                white_alpha, rows_cream,
                white_alpha, rows_brown
            );

            size_t head_len = p_white - cur_xml;
            size_t ball_len = strlen(extra_balls);
            size_t tail_len = strlen(p_after_white);

            char *new_buf = (char *)malloc(head_len + ball_len + tail_len + 1);
            if (new_buf) {
                memcpy(new_buf, cur_xml, head_len);
                memcpy(new_buf + head_len, extra_balls, ball_len);
                memcpy(new_buf + head_len + ball_len, p_after_white, tail_len);
                new_buf[head_len + ball_len + tail_len] = '\0';
                free(cur_xml);
                cur_xml = new_buf;
            }
        }

        /* Replace NEXT_BALL cols=6 with cols=11 and baDotz_extra */
        char *p_next = strstr(cur_xml, "<Image id=\"NEXT_BALL\"");
        if (p_next) {
            char *p_after_next = strstr(p_next, "/>");
            if (p_after_next) p_after_next += 2;
            else p_after_next = p_next + strlen("<Image id=\"NEXT_BALL\"");

            const char *next_tag = "<Image id=\"NEXT_BALL\"\t\t\t\t\t\tpath=\"baDotz_extra\" cols=12 />";
            size_t head_len = p_next - cur_xml;
            size_t tag_len = strlen(next_tag);
            size_t tail_len = strlen(p_after_next);

            char *new_buf = (char *)malloc(head_len + tag_len + tail_len + 1);
            if (new_buf) {
                memcpy(new_buf, cur_xml, head_len);
                memcpy(new_buf + head_len, next_tag, tag_len);
                memcpy(new_buf + head_len + tag_len, p_after_next, tail_len);
                new_buf[head_len + tag_len + tail_len] = '\0';
                free(cur_xml);
                cur_xml = new_buf;
            }
        }

        /* Inject 30 Powerups */
        const char *pwr_acc =
            "\r\n<Image id=\"ORANGE_ACCURACY\"\t\t\t\t\tpath=\"baAccuracyOrange\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"NAVY_ACCURACY\"\t\t\t\t\tpath=\"baAccuracyNavy\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"CYAN_ACCURACY\"\t\t\t\t\tpath=\"baAccuracyCyan\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"BLACK_ACCURACY\"\t\t\t\t\tpath=\"baAccuracyBlack\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"CREAM_ACCURACY\"\t\t\t\t\tpath=\"baAccuracyCream\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"BROWN_ACCURACY\"\t\t\t\t\tpath=\"baAccuracyBrown\" alphaimage=\"_ballalpha\" />";
        char *n_acc = insert_after_tag(cur_xml, "id=\"WHITE_ACCURACY\"", pwr_acc);
        if (n_acc) { free(cur_xml); cur_xml = n_acc; }

        const char *pwr_bck =
            "\r\n<Image id=\"ORANGE_BACKWARDS\"\t\t\t\t\tpath=\"baBackwardsOrange\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"NAVY_BACKWARDS\"\t\t\t\t\tpath=\"baBackwardsNavy\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"CYAN_BACKWARDS\"\t\t\t\t\tpath=\"baBackwardsCyan\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"BLACK_BACKWARDS\"\t\t\t\t\tpath=\"baBackwardsBlack\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"CREAM_BACKWARDS\"\t\t\t\t\tpath=\"baBackwardsCream\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"BROWN_BACKWARDS\"\t\t\t\t\tpath=\"baBackwardsBrown\" alphaimage=\"_ballalpha\" />";
        char *n_bck = insert_after_tag(cur_xml, "id=\"WHITE_BACKWARDS\"", pwr_bck);
        if (n_bck) { free(cur_xml); cur_xml = n_bck; }

        const char *pwr_slw =
            "\r\n<Image id=\"ORANGE_SLOW\"\t\t\t\t\tpath=\"baSlowOrange\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"NAVY_SLOW\"\t\t\t\t\tpath=\"baSlowNavy\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"CYAN_SLOW\"\t\t\t\t\tpath=\"baSlowCyan\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"BLACK_SLOW\"\t\t\t\t\tpath=\"baSlowBlack\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"CREAM_SLOW\"\t\t\t\t\tpath=\"baSlowCream\" alphaimage=\"_ballalpha\" />\r\n"
            "<Image id=\"BROWN_SLOW\"\t\t\t\t\tpath=\"baSlowBrown\" alphaimage=\"_ballalpha\" />";
        char *n_slw = insert_after_tag(cur_xml, "id=\"WHITE_SLOW\"", pwr_slw);
        if (n_slw) { free(cur_xml); cur_xml = n_slw; }

        const char *pwr_bmb =
            "\r\n<Image id=\"ORANGE_BOMB\"\t\t\t\t\tpath=\"baBombOrange\" alphaimage=\"_baBomb\" />\r\n"
            "<Image id=\"NAVY_BOMB\"\t\t\t\t\tpath=\"baBombNavy\" alphaimage=\"_baBomb\" />\r\n"
            "<Image id=\"CYAN_BOMB\"\t\t\t\t\tpath=\"baBombCyan\" alphaimage=\"_baBomb\" />\r\n"
            "<Image id=\"BLACK_BOMB\"\t\t\t\t\tpath=\"baBombBlack\" alphaimage=\"_baBomb\" />\r\n"
            "<Image id=\"CREAM_BOMB\"\t\t\t\t\tpath=\"baBombCream\" alphaimage=\"_baBomb\" />\r\n"
            "<Image id=\"BROWN_BOMB\"\t\t\t\t\tpath=\"baBombBrown\" alphaimage=\"_baBomb\" />";
        char *n_bmb = insert_after_tag(cur_xml, "id=\"WHITE_BOMB\"", pwr_bmb);
        if (n_bmb) { free(cur_xml); cur_xml = n_bmb; }

        const char *pwr_lgt =
            "\r\n<Image id=\"ORANGE_LIGHT\"\t\t\t\t\tpath=\"baLightOrange\" alphaimage=\"_baLight\" />\r\n"
            "<Image id=\"NAVY_LIGHT\"\t\t\t\t\tpath=\"baLightNavy\" alphaimage=\"_baLight\" />\r\n"
            "<Image id=\"CYAN_LIGHT\"\t\t\t\t\tpath=\"baLightCyan\" alphaimage=\"_baLight\" />\r\n"
            "<Image id=\"BLACK_LIGHT\"\t\t\t\t\tpath=\"baLightBlack\" alphaimage=\"_baLight\" />\r\n"
            "<Image id=\"CREAM_LIGHT\"\t\t\t\t\tpath=\"baLightCream\" alphaimage=\"_baLight\" />\r\n"
            "<Image id=\"BROWN_LIGHT\"\t\t\t\t\tpath=\"baLightBrown\" alphaimage=\"_baLight\" />";
        char *n_lgt = insert_after_tag(cur_xml, "id=\"WHITE_LIGHT\"", pwr_lgt);
        if (n_lgt) { free(cur_xml); cur_xml = n_lgt; }
    }

    /* 5. Write properties/resources_extra.xml */
    char extra_xml_path[MAX_PATH];
    snprintf(extra_xml_path, sizeof(extra_xml_path), "%s\\resources_extra.xml", prop_dir);
    FILE *f_out = fopen(extra_xml_path, "wb");
    if (f_out) {
        fwrite(cur_xml, 1, strlen(cur_xml), f_out);
        fclose(f_out);
        if (logger) {
            char log_buf[256];
            snprintf(log_buf, sizeof(log_buf), "  [OK] Generated properties\\resources_extra.xml (%s)",
                     is_lite ? "Lite Edition: 6-color" : "Full Edition: 12-color & 30 powerups");
            logger(log_buf);
        }
    }
    free(cur_xml);

    return true;
}

bool zc_asset_patch_custom_resolution(
    const char *target_zuma_dir,
    int width,
    int height,
    const bool *comp_checked,
    zc_log_fn logger
) {
    if (!target_zuma_dir) return false;
    if (width == 640 && height == 480) {
        if (logger) logger("  [INFO] Target is 640x480 vanilla default. Custom resolution assets omitted.");
        return true;
    }

    char custom_dir[MAX_PATH];
    snprintf(custom_dir, sizeof(custom_dir), "%s\\imagescustomres", target_zuma_dir);
    create_dir_if_missing(custom_dir);

    char log_buf[256];
    snprintf(log_buf, sizeof(log_buf), "  [*] Generating high-resolution viewport assets for %dx%d...", width, height);
    if (logger) logger(log_buf);

    /* 1. Procedurally assemble seamless widescreen menubar */
    if (!comp_checked || comp_checked[109 /* menubar.jpg & _menubar.gif */]) {
        zc_generate_custom_menubar(target_zuma_dir, width, height, logger);
    }

    /* 2. Procedurally scale all UI buttons, frames, and backgrounds */
    bool any_customres = false;
    if (!comp_checked) {
        any_customres = true;
    } else {
        for (int i = 54; i <= 123; ++i) {
            if (comp_checked[i]) {
                any_customres = true;
                break;
            }
        }
    }
    if (any_customres) {
        zc_generate_scaled_ui_assets(target_zuma_dir, width, height, logger);
    }

    return true;
}
