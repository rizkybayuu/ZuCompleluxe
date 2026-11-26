#include "zc_patcher_clay_app.h"
#include "zc_clay_gles.h"
#include "../../../common/zc_android_pe_patcher.h"
#include "../../../common/zc_edition_caps.h"
#include "../../../common/zc_ico_extract.h"

#include <android/log.h>
#include <android/native_window_jni.h>
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ZcPatcherJni", __VA_ARGS__)

static JavaVM *s_jvm = NULL;
static jobject s_activity_ref = NULL;
static ANativeWindow *s_window = NULL;

static JNIEnv *get_env(bool *out_attached) {
    if (out_attached) *out_attached = false;
    if (!s_jvm) return NULL;
    JNIEnv *env = NULL;
    jint rc = (*s_jvm)->GetEnv(s_jvm, (void **)&env, JNI_VERSION_1_6);
    if (rc == JNI_EDETACHED) {
        if ((*s_jvm)->AttachCurrentThread(s_jvm, &env, NULL) == 0) {
            if (out_attached) *out_attached = true;
            return env;
        }
        return NULL;
    }
    return (rc == JNI_OK) ? env : NULL;
}

static void call_void_activity_method(const char *name) {
    if (!s_activity_ref) return;
    bool attached = false;
    JNIEnv *env = get_env(&attached);
    if (!env) return;
    jclass cls = (*env)->GetObjectClass(env, s_activity_ref);
    jmethodID mid = cls ? (*env)->GetMethodID(env, cls, name, "()V") : NULL;
    if (mid) (*env)->CallVoidMethod(env, s_activity_ref, mid);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    if (attached) (*s_jvm)->DetachCurrentThread(s_jvm);
}

static void cb_browse_folder(void)      { call_void_activity_method("onNativeBrowseFolder"); }
static void cb_start_patch(void)        { call_void_activity_method("onNativeStartPatch"); }
static void cb_start_restore(void)      { call_void_activity_method("onNativeStartRestore"); }
static void cb_launch_game(void)        { call_void_activity_method("onNativeLaunchGame"); }
static void cb_req_permissions(void)    { call_void_activity_method("onNativeRequestPermissions"); }
static void cb_exit_app(void)           { call_void_activity_method("onNativeExitApp"); }

static void cb_request_text_edit(int target_id, const char *title, const char *init_val, bool numeric) {
    if (!s_activity_ref) return;
    bool attached = false;
    JNIEnv *env = get_env(&attached);
    if (!env) return;
    jclass cls = (*env)->GetObjectClass(env, s_activity_ref);
    jmethodID mid = cls ? (*env)->GetMethodID(env, cls, "onNativeRequestTextEdit",
                                              "(ILjava/lang/String;Ljava/lang/String;Z)V") : NULL;
    if (mid) {
        jstring jt = (*env)->NewStringUTF(env, title ? title : "");
        jstring jv = (*env)->NewStringUTF(env, init_val ? init_val : "");
        (*env)->CallVoidMethod(env, s_activity_ref, mid, (jint)target_id, jt, jv, (jboolean)numeric);
        (*env)->DeleteLocalRef(env, jt);
        (*env)->DeleteLocalRef(env, jv);
    }
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    if (attached) (*s_jvm)->DetachCurrentThread(s_jvm);
}

static void cb_open_url(const char *url) {
    if (!s_activity_ref || !url) return;
    bool attached = false;
    JNIEnv *env = get_env(&attached);
    if (!env) return;
    jclass cls = (*env)->GetObjectClass(env, s_activity_ref);
    jmethodID mid = cls ? (*env)->GetMethodID(env, cls, "onNativeOpenUrl", "(Ljava/lang/String;)V") : NULL;
    if (mid) {
        jstring ju = (*env)->NewStringUTF(env, url);
        (*env)->CallVoidMethod(env, s_activity_ref, mid, ju);
        (*env)->DeleteLocalRef(env, ju);
    }
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    if (attached) (*s_jvm)->DetachCurrentThread(s_jvm);
}

static void native_pe_logger(const char *msg) {
    zc_patcher_app_log(msg);
}

JNIEXPORT jint JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeIsLite(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return ZUCOMPLELUXE_EDITION_LITE;
}

JNIEXPORT jboolean JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeIsFullGameMode(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return zc_patcher_app_is_full_game_mode() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeGetAppName(JNIEnv *env, jclass cls) {
    (void)cls;
    char app_name[64] = {0};
    zc_patcher_app_get_app_name(app_name, sizeof(app_name));
    return (*env)->NewStringUTF(env, app_name[0] ? app_name : "Zuma Deluxe");
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeInitApp(
    JNIEnv *env, jclass cls, jobject activity, jstring j_config_dir, jstring j_default_dir) {
    (void)cls;
    (*env)->GetJavaVM(env, &s_jvm);
    if (s_activity_ref) {
        (*env)->DeleteGlobalRef(env, s_activity_ref);
        s_activity_ref = NULL;
    }
    if (activity) {
        s_activity_ref = (*env)->NewGlobalRef(env, activity);
    }

    const char *cfg = j_config_dir ? (*env)->GetStringUTFChars(env, j_config_dir, NULL) : NULL;
    const char *def = j_default_dir ? (*env)->GetStringUTFChars(env, j_default_dir, NULL) : NULL;

    zc_patcher_host_cbs_t cbs = {
        .on_browse_folder     = cb_browse_folder,
        .on_request_text_edit = cb_request_text_edit,
        .on_start_patch       = cb_start_patch,
        .on_start_restore     = cb_start_restore,
        .on_launch_game       = cb_launch_game,
        .on_request_permissions = cb_req_permissions,
        .on_open_url          = cb_open_url,
        .on_exit_app          = cb_exit_app
    };
    zc_patcher_app_init(ZUCOMPLELUXE_EDITION_LITE != 0, cfg ? cfg : "", def ? def : "", &cbs);

    if (cfg) (*env)->ReleaseStringUTFChars(env, j_config_dir, cfg);
    if (def) (*env)->ReleaseStringUTFChars(env, j_default_dir, def);
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeUploadFontAtlas(
    JNIEnv *env, jclass cls,
    jint atlas_w, jint atlas_h, jfloat base_px,
    jfloatArray j_adv, jfloatArray j_u0, jfloatArray j_v0, jfloatArray j_u1, jfloatArray j_v1,
    jfloatArray j_gw, jfloatArray j_gh, jfloatArray j_asc, jfloatArray j_lh,
    jbyteArray j_alpha) {
    (void)cls;
    zc_font_atlas_info_t info;
    memset(&info, 0, sizeof(info));
    info.atlas_w = atlas_w;
    info.atlas_h = atlas_h;
    info.base_px_size = base_px;

    int tot = ZC_FONT_COUNT * ZC_ATLAS_CHAR_COUNT;
    (*env)->GetFloatArrayRegion(env, j_adv, 0, tot, &info.advance[0][0]);
    (*env)->GetFloatArrayRegion(env, j_u0,  0, tot, &info.u0[0][0]);
    (*env)->GetFloatArrayRegion(env, j_v0,  0, tot, &info.v0[0][0]);
    (*env)->GetFloatArrayRegion(env, j_u1,  0, tot, &info.u1[0][0]);
    (*env)->GetFloatArrayRegion(env, j_v1,  0, tot, &info.v1[0][0]);
    (*env)->GetFloatArrayRegion(env, j_gw,  0, tot, &info.gw[0][0]);
    (*env)->GetFloatArrayRegion(env, j_gh,  0, tot, &info.gh[0][0]);
    (*env)->GetFloatArrayRegion(env, j_asc, 0, ZC_FONT_COUNT, info.ascent);
    (*env)->GetFloatArrayRegion(env, j_lh,  0, ZC_FONT_COUNT, info.line_h);

    jsize len = (*env)->GetArrayLength(env, j_alpha);
    jbyte *px = (*env)->GetByteArrayElements(env, j_alpha, NULL);
    if (px && len >= atlas_w * atlas_h) {
        zc_clay_gles_upload_atlas(&info, (const uint8_t *)px, false);
    }
    if (px) (*env)->ReleaseByteArrayElements(env, j_alpha, px, JNI_ABORT);
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeSurfaceCreated(JNIEnv *env, jclass cls, jobject surface) {
    (void)cls;
    if (s_window) {
        zc_clay_gles_shutdown();
        ANativeWindow_release(s_window);
        s_window = NULL;
    }
    s_window = ANativeWindow_fromSurface(env, surface);
    if (s_window) {
        zc_clay_gles_init(s_window);
    }
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeSurfaceChanged(
    JNIEnv *env, jclass cls, jint width, jint height, jfloat density) {
    (void)env; (void)cls;
    zc_clay_gles_resize(width, height, density);
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeSurfaceDestroyed(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    zc_clay_gles_shutdown();
    if (s_window) {
        ANativeWindow_release(s_window);
        s_window = NULL;
    }
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeRenderFrame(JNIEnv *env, jclass cls, jfloat dt_sec) {
    (void)env; (void)cls;
    zc_patcher_app_draw_frame(dt_sec);
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeOnTouch(
    JNIEnv *env, jclass cls, jint action, jfloat x, jfloat y) {
    (void)env; (void)cls;
    zc_patcher_app_on_touch(action, x, y);
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeOnScroll(
    JNIEnv *env, jclass cls, jfloat x, jfloat y, jfloat dx, jfloat dy) {
    (void)env; (void)cls;
    zc_patcher_app_on_scroll(x, y, dx, dy);
}

JNIEXPORT jboolean JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeOnBackPressed(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return zc_patcher_app_on_back_pressed() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeSetPermissions(
    JNIEnv *env, jclass cls, jboolean all_files, jboolean install_unknown) {
    (void)env; (void)cls;
    zc_patcher_app_set_permissions(all_files == JNI_TRUE, install_unknown == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeSetFolder(JNIEnv *env, jclass cls, jstring j_dir) {
    (void)cls;
    if (!j_dir) return;
    const char *dir = (*env)->GetStringUTFChars(env, j_dir, NULL);
    if (dir) {
        zc_patcher_app_set_folder(dir);
        (*env)->ReleaseStringUTFChars(env, j_dir, dir);
    }
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeApplyTextEdit(
    JNIEnv *env, jclass cls, jint target_id, jstring j_text) {
    (void)cls;
    if (!j_text) return;
    const char *txt = (*env)->GetStringUTFChars(env, j_text, NULL);
    if (txt) {
        zc_patcher_app_apply_text_edit(target_id, txt);
        (*env)->ReleaseStringUTFChars(env, j_text, txt);
    }
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeLog(JNIEnv *env, jclass cls, jstring j_msg) {
    (void)cls;
    if (!j_msg) return;
    const char *msg = (*env)->GetStringUTFChars(env, j_msg, NULL);
    if (msg) {
        zc_patcher_app_log(msg);
        (*env)->ReleaseStringUTFChars(env, j_msg, msg);
    }
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeSetStatus(
    JNIEnv *env, jclass cls, jint led_kind, jstring j_status) {
    (void)cls;
    const char *st = j_status ? (*env)->GetStringUTFChars(env, j_status, NULL) : NULL;
    zc_patcher_app_set_status(led_kind, st ? st : "");
    if (st) (*env)->ReleaseStringUTFChars(env, j_status, st);
}

JNIEXPORT jstring JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeRunPePatchAndExtractIcon(
    JNIEnv *env, jclass cls, jstring j_assets_root, jstring j_out_icon_png) {
    (void)cls;
    const char *assets_root = j_assets_root ? (*env)->GetStringUTFChars(env, j_assets_root, NULL) : NULL;
    const char *out_png     = j_out_icon_png ? (*env)->GetStringUTFChars(env, j_out_icon_png, NULL) : NULL;

    char dir_path[512] = {0};
    bool is_lite = false, full_game_mode = false, official_spheres = false;
    int target_w = 1200, target_h = 675;
    bool comp_checked[ZC_COMP_COUNT];
    zc_patcher_app_get_patch_params(dir_path, sizeof(dir_path),
                                    &is_lite, &full_game_mode, &official_spheres,
                                    &target_w, &target_h, comp_checked);

    zc_patcher_app_set_busy(true, "Patching Zuma.exe...");

    zc_android_patch_opts_t opts = {
        .target_dir = dir_path,
        .assets_root_dir = assets_root,
        .is_lite = is_lite,
        .full_game_mode = full_game_mode,
        .official_spheres = official_spheres,
        .width = target_w,
        .height = target_h,
        .comp_checked = comp_checked,
        .logger = native_pe_logger
    };
    zc_android_patch_result_t res;
    bool ok = zc_android_patch_game(&opts, &res);
    jstring ret = NULL;

    if (ok && out_png) {
        zc_patcher_app_sync_target_conf();
        ZcExtractedPngInfo info = {0};
        int irc = zc_pe_icon_to_png(res.exe_path, out_png, 0, &info);
        if (irc != 0) {
            char err_msg[256];
            snprintf(err_msg, sizeof(err_msg), "[ERROR] Failed to extract RT_ICON from Zuma.exe (rc=%d).", irc);
            zc_patcher_app_log(err_msg);
            zc_patcher_app_set_status(3, "Icon extraction failed");
            zc_patcher_app_set_busy(false, NULL);
        } else {
            char msg[256];
            snprintf(msg, sizeof(msg), "[APK] Extracted Zuma.exe RT_ICON (%ux%u, %zu bytes).",
                     info.width, info.height, info.png_bytes);
            zc_patcher_app_log(msg);

            char cfg[1024];
            snprintf(cfg, sizeof(cfg),
                     "game_dir=%s\nmode=%s\nedition=%s\nwidth=%d\nheight=%d\n",
                     dir_path,
                     full_game_mode ? "full_game" : "patch_only",
                     is_lite ? "lite" : "full",
                     res.patched_w, res.patched_h);
            ret = (*env)->NewStringUTF(env, cfg);
        }
    } else {
        zc_patcher_app_set_status(3, res.message[0] ? res.message : "PE patching failed");
        zc_patcher_app_set_busy(false, NULL);
    }

    if (assets_root) (*env)->ReleaseStringUTFChars(env, j_assets_root, assets_root);
    if (out_png)     (*env)->ReleaseStringUTFChars(env, j_out_icon_png, out_png);
    return ret;
}

JNIEXPORT void JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeFinishBusy(
    JNIEnv *env, jclass cls, jint led_kind, jstring j_status) {
    (void)cls;
    const char *st = j_status ? (*env)->GetStringUTFChars(env, j_status, NULL) : NULL;
    zc_patcher_app_set_status(led_kind, st ? st : "");
    zc_patcher_app_set_busy(false, NULL);
    if (st) (*env)->ReleaseStringUTFChars(env, j_status, st);
}

JNIEXPORT jboolean JNICALL
Java_com_rizkybayuu_zucompleluxe_PatcherNative_nativeRunRestore(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    char dir_path[512] = {0};
    zc_patcher_app_get_patch_params(dir_path, sizeof(dir_path), NULL, NULL, NULL, NULL, NULL, NULL);
    zc_patcher_app_set_busy(true, "Restoring original Zuma.exe...");
    char err[256] = {0};
    bool ok = zc_android_restore_game(dir_path, native_pe_logger, err, sizeof(err));
    zc_patcher_app_set_status(ok ? 2 : 3,
                              ok ? "Original Zuma.exe restored" : (err[0] ? err : "Restore failed"));
    zc_patcher_app_set_busy(false, NULL);
    return ok ? JNI_TRUE : JNI_FALSE;
}
