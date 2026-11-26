#define CLAY_IMPLEMENTATION
#include "zc_clay_gles.h"

#include <android/log.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "ZcClayGles", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ZcClayGles", __VA_ARGS__)

static pthread_mutex_t s_gl_lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    GLuint prog;
    GLint a_pos;
    GLint a_uv;
    GLint u_screen;
    GLint u_mode;
    GLint u_rect;
    GLint u_radii;
    GLint u_border;
    GLint u_color;
    GLint u_tex;
} gl_prog_t;

static struct {
    ANativeWindow *window;
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    EGLConfig  config;
    int fb_w;
    int fb_h;
    float density;
    float ui_scale;
    float logical_w;
    float logical_h;

    bool has_pending_resize;
    int pending_w;
    int pending_h;
    float pending_density;

    gl_prog_t rect_prog;
    gl_prog_t text_prog;
    gl_prog_t solid_prog;

    GLuint atlas_tex;
    zc_font_atlas_info_t atlas;
    uint8_t *atlas_rgba;
    bool atlas_dirty;

    uint8_t *clay_mem;
    bool clay_init_done;
} s_gl;

static const char *kVertSrc =
    "attribute vec2 aPos;\n"
    "attribute vec2 aUv;\n"
    "uniform vec2 uScreen;\n"
    "varying vec2 vUv;\n"
    "varying vec2 vLogPos;\n"
    "void main() {\n"
    "    vUv = aUv;\n"
    "    vLogPos = aPos;\n"
    "    vec2 ndc = vec2((aPos.x / uScreen.x) * 2.0 - 1.0, 1.0 - (aPos.y / uScreen.y) * 2.0);\n"
    "    gl_Position = vec4(ndc, 0.0, 1.0);\n"
    "}\n";

static const char *kRectFragSrc =
    "precision mediump float;\n"
    "varying vec2 vUv;\n"
    "varying vec2 vLogPos;\n"
    "uniform int uMode;\n"
    "uniform vec4 uRect;\n"
    "uniform vec4 uRadii;\n"
    "uniform vec4 uBorder;\n"
    "uniform vec4 uColor;\n"
    "float sdRoundBox(vec2 p, vec2 halfSz, float r) {\n"
    "    vec2 q = abs(p) - halfSz + vec2(r);\n"
    "    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;\n"
    "}\n"
    "float pickRadius(vec2 p) {\n"
    "    float rTop = (p.x < 0.0) ? uRadii.x : uRadii.y;\n"
    "    float rBot = (p.x < 0.0) ? uRadii.w : uRadii.z;\n"
    "    return (p.y < 0.0) ? rTop : rBot;\n"
    "}\n"
    "void main() {\n"
    "    vec2 halfSz = uRect.zw * 0.5;\n"
    "    vec2 center = uRect.xy + halfSz;\n"
    "    vec2 p = vLogPos - center;\n"
    "    float r = clamp(pickRadius(p), 0.0, min(halfSz.x, halfSz.y));\n"
    "    float d = sdRoundBox(p, halfSz, r);\n"
    "    if (uMode == 0) {\n"
    "        float alpha = 1.0 - smoothstep(-0.75, 0.75, d);\n"
    "        gl_FragColor = vec4(uColor.rgb, uColor.a * alpha);\n"
    "        return;\n"
    "    }\n"
    "    float bw = max(max(uBorder.x, uBorder.z), max(uBorder.y, uBorder.w));\n"
    "    vec2 innerHalf = max(vec2(0.0), halfSz - vec2(max(uBorder.w, uBorder.y), max(uBorder.x, uBorder.z)));\n"
    "    if (min(min(uBorder.x, uBorder.z), min(uBorder.y, uBorder.w)) < 0.01) {\n"
    "        bool inEdge = false;\n"
    "        if (uBorder.x > 0.0 && (vLogPos.y - uRect.y) <= uBorder.x) inEdge = true;\n"
    "        if (uBorder.z > 0.0 && (uRect.y + uRect.w - vLogPos.y) <= uBorder.z) inEdge = true;\n"
    "        if (uBorder.w > 0.0 && (vLogPos.x - uRect.x) <= uBorder.w) inEdge = true;\n"
    "        if (uBorder.y > 0.0 && (uRect.x + uRect.z - vLogPos.x) <= uBorder.y) inEdge = true;\n"
    "        gl_FragColor = inEdge ? uColor : vec4(0.0);\n"
    "        return;\n"
    "    }\n"
    "    float ir = max(0.0, r - bw);\n"
    "    float dIn = sdRoundBox(p, innerHalf, ir);\n"
    "    float outAlpha = 1.0 - smoothstep(-0.75, 0.75, d);\n"
    "    float inAlpha  = smoothstep(-0.75, 0.75, dIn);\n"
    "    gl_FragColor = vec4(uColor.rgb, uColor.a * outAlpha * inAlpha);\n"
    "}\n";

static const char *kTextFragSrc =
    "precision mediump float;\n"
    "varying vec2 vUv;\n"
    "uniform vec4 uColor;\n"
    "uniform sampler2D uTex;\n"
    "void main() {\n"
    "    float a = texture2D(uTex, vUv).a;\n"
    "    gl_FragColor = vec4(uColor.rgb, uColor.a * a);\n"
    "}\n";

static const char *kSolidFragSrc =
    "precision mediump float;\n"
    "uniform vec4 uColor;\n"
    "void main() {\n"
    "    gl_FragColor = uColor;\n"
    "}\n";

static GLuint compile_shader(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512] = {0};
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        LOGE("Shader compile error: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static bool build_program(gl_prog_t *out, const char *frag_src) {
    memset(out, 0, sizeof(*out));
    GLuint vs = compile_shader(GL_VERTEX_SHADER, kVertSrc);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, frag_src);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }
    out->prog = glCreateProgram();
    glAttachShader(out->prog, vs);
    glAttachShader(out->prog, fs);
    glLinkProgram(out->prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    out->a_pos    = glGetAttribLocation(out->prog, "aPos");
    out->a_uv     = glGetAttribLocation(out->prog, "aUv");
    out->u_screen = glGetUniformLocation(out->prog, "uScreen");
    out->u_mode   = glGetUniformLocation(out->prog, "uMode");
    out->u_rect   = glGetUniformLocation(out->prog, "uRect");
    out->u_radii  = glGetUniformLocation(out->prog, "uRadii");
    out->u_border = glGetUniformLocation(out->prog, "uBorder");
    out->u_color  = glGetUniformLocation(out->prog, "uColor");
    out->u_tex    = glGetUniformLocation(out->prog, "uTex");
    return true;
}

static void clay_err_handler(Clay_ErrorData errorText) {
    LOGE("Clay error: %.*s", errorText.errorText.length, errorText.errorText.chars);
}

static void update_logical_dims(void) {
    if (s_gl.fb_w <= 0) s_gl.fb_w = 1080;
    if (s_gl.fb_h <= 0) s_gl.fb_h = 1920;
    if (s_gl.density <= 0.5f) s_gl.density = 2.5f;

    float target_scale = s_gl.density * 0.78f;
    if (s_gl.fb_w < s_gl.fb_h && (float)s_gl.fb_w / target_scale < 460.0f) {
        target_scale = (float)s_gl.fb_w / 460.0f;
    }
    if (target_scale < 1.2f) target_scale = 1.2f;
    if (target_scale > 3.2f) target_scale = 3.2f;

    s_gl.ui_scale = target_scale;
    s_gl.logical_w = (float)s_gl.fb_w / target_scale;
    s_gl.logical_h = (float)s_gl.fb_h / target_scale;
}

static void upload_atlas_tex_locked(void) {
    pthread_mutex_lock(&s_gl_lock);
    if (s_gl.atlas_dirty && s_gl.atlas_rgba && s_gl.context != EGL_NO_CONTEXT &&
        s_gl.atlas.atlas_w > 0 && s_gl.atlas.atlas_h > 0) {
        if (!s_gl.atlas_tex) {
            glGenTextures(1, &s_gl.atlas_tex);
        }
        glBindTexture(GL_TEXTURE_2D, s_gl.atlas_tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, s_gl.atlas.atlas_w, s_gl.atlas.atlas_h,
                     0, GL_RGBA, GL_UNSIGNED_BYTE, s_gl.atlas_rgba);
        s_gl.atlas_dirty = false;
        s_gl.atlas.uploaded = true;
        LOGI("Uploaded font atlas texture (%dx%d texId=%u)",
             s_gl.atlas.atlas_w, s_gl.atlas.atlas_h, s_gl.atlas_tex);
    }
    pthread_mutex_unlock(&s_gl_lock);
}

bool zc_clay_gles_init(ANativeWindow *window) {
    if (!window) return false;
    zc_clay_gles_shutdown();

    s_gl.window = window;
    s_gl.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (s_gl.display == EGL_NO_DISPLAY) return false;
    if (!eglInitialize(s_gl.display, NULL, NULL)) return false;

    const EGLint cfg_attr[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
        EGL_RED_SIZE,   8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE,  8,
        EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLint num_cfg = 0;
    if (!eglChooseConfig(s_gl.display, cfg_attr, &s_gl.config, 1, &num_cfg) || num_cfg < 1) {
        LOGE("eglChooseConfig failed");
        return false;
    }

    s_gl.surface = eglCreateWindowSurface(s_gl.display, s_gl.config,
                                          (EGLNativeWindowType)(uintptr_t)window, NULL);
    if (s_gl.surface == EGL_NO_SURFACE) {
        LOGE("eglCreateWindowSurface failed: 0x%x", eglGetError());
        return false;
    }

    const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    s_gl.context = eglCreateContext(s_gl.display, s_gl.config, EGL_NO_CONTEXT, ctx_attr);
    if (s_gl.context == EGL_NO_CONTEXT) {
        LOGE("eglCreateContext failed: 0x%x", eglGetError());
        return false;
    }
    if (!eglMakeCurrent(s_gl.display, s_gl.surface, s_gl.surface, s_gl.context)) {
        LOGE("eglMakeCurrent failed");
        return false;
    }

    eglQuerySurface(s_gl.display, s_gl.surface, EGL_WIDTH,  &s_gl.fb_w);
    eglQuerySurface(s_gl.display, s_gl.surface, EGL_HEIGHT, &s_gl.fb_h);
    update_logical_dims();

    build_program(&s_gl.rect_prog,  kRectFragSrc);
    build_program(&s_gl.text_prog,  kTextFragSrc);
    build_program(&s_gl.solid_prog, kSolidFragSrc);

    if (!s_gl.clay_init_done) {
        uint32_t arena_sz = Clay_MinMemorySize();
        if (arena_sz < 8u * 1024u * 1024u) arena_sz = 8u * 1024u * 1024u;
        s_gl.clay_mem = (uint8_t *)malloc(arena_sz);
        Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(arena_sz, s_gl.clay_mem);
        Clay_Initialize(arena, (Clay_Dimensions){ s_gl.logical_w, s_gl.logical_h },
                        (Clay_ErrorHandler){ clay_err_handler, NULL });
        Clay_SetMeasureTextFunction(zc_clay_gles_measure_text, NULL);
        s_gl.clay_init_done = true;
    } else {
        Clay_SetLayoutDimensions((Clay_Dimensions){ s_gl.logical_w, s_gl.logical_h });
    }

    pthread_mutex_lock(&s_gl_lock);
    if (s_gl.atlas_rgba) s_gl.atlas_dirty = true;
    pthread_mutex_unlock(&s_gl_lock);
    upload_atlas_tex_locked();

    LOGI("Initialized GLES2 on render thread (%dx%d -> %.1fx%.1f scale=%.2f)",
         s_gl.fb_w, s_gl.fb_h, s_gl.logical_w, s_gl.logical_h, s_gl.ui_scale);
    return true;
}

void zc_clay_gles_shutdown(void) {
    if (s_gl.display != EGL_NO_DISPLAY) {
        if (s_gl.surface != EGL_NO_SURFACE && s_gl.context != EGL_NO_CONTEXT) {
            eglMakeCurrent(s_gl.display, s_gl.surface, s_gl.surface, s_gl.context);
        }
        if (s_gl.rect_prog.prog)  { glDeleteProgram(s_gl.rect_prog.prog);  s_gl.rect_prog.prog = 0; }
        if (s_gl.text_prog.prog)  { glDeleteProgram(s_gl.text_prog.prog);  s_gl.text_prog.prog = 0; }
        if (s_gl.solid_prog.prog) { glDeleteProgram(s_gl.solid_prog.prog); s_gl.solid_prog.prog = 0; }
        if (s_gl.atlas_tex) { glDeleteTextures(1, &s_gl.atlas_tex); s_gl.atlas_tex = 0; }
        eglMakeCurrent(s_gl.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (s_gl.context != EGL_NO_CONTEXT) { eglDestroyContext(s_gl.display, s_gl.context); s_gl.context = EGL_NO_CONTEXT; }
        if (s_gl.surface != EGL_NO_SURFACE) { eglDestroySurface(s_gl.display, s_gl.surface); s_gl.surface = EGL_NO_SURFACE; }
        eglTerminate(s_gl.display);
        s_gl.display = EGL_NO_DISPLAY;
    }
    s_gl.window = NULL;
    pthread_mutex_lock(&s_gl_lock);
    if (s_gl.atlas_rgba) s_gl.atlas_dirty = true;
    s_gl.atlas.uploaded = false;
    pthread_mutex_unlock(&s_gl_lock);
}

void zc_clay_gles_resize(int width, int height, float density) {
    pthread_mutex_lock(&s_gl_lock);
    s_gl.pending_w = width;
    s_gl.pending_h = height;
    s_gl.pending_density = density;
    s_gl.has_pending_resize = true;
    pthread_mutex_unlock(&s_gl_lock);
}

void zc_clay_gles_upload_atlas(const zc_font_atlas_info_t *info, const uint8_t *pixels, bool is_rgba) {
    if (!info || !pixels || info->atlas_w <= 0 || info->atlas_h <= 0) return;

    size_t px_count = (size_t)info->atlas_w * (size_t)info->atlas_h;
    uint8_t *rgba = (uint8_t *)malloc(px_count * 4);
    if (!rgba) return;

    size_t non_zero = 0;
    if (is_rgba) {
        memcpy(rgba, pixels, px_count * 4);
        for (size_t i = 0; i < px_count; ++i) {
            if (rgba[i * 4 + 3] > 0) non_zero++;
        }
    } else {
        for (size_t i = 0; i < px_count; ++i) {
            uint8_t a = pixels[i];
            if (a > 0) non_zero++;
            rgba[i * 4 + 0] = 255;
            rgba[i * 4 + 1] = 255;
            rgba[i * 4 + 2] = 255;
            rgba[i * 4 + 3] = a;
        }
    }

    pthread_mutex_lock(&s_gl_lock);
    memcpy(&s_gl.atlas, info, sizeof(*info));
    s_gl.atlas.uploaded = true;
    free(s_gl.atlas_rgba);
    s_gl.atlas_rgba = rgba;
    s_gl.atlas_dirty = true;
    pthread_mutex_unlock(&s_gl_lock);

    LOGI("Staged font atlas %dx%d (nonZeroAlpha=%zu / %zu)",
         info->atlas_w, info->atlas_h, non_zero, px_count);
}

float zc_clay_gles_logical_w(void) { return s_gl.logical_w; }
float zc_clay_gles_logical_h(void) { return s_gl.logical_h; }
float zc_clay_gles_ui_scale(void)  { return s_gl.ui_scale; }
int   zc_clay_gles_fb_w(void)      { return s_gl.fb_w; }
int   zc_clay_gles_fb_h(void)      { return s_gl.fb_h; }

Clay_Dimensions zc_clay_gles_measure_text(Clay_StringSlice text, Clay_TextElementConfig *config, void *userData) {
    (void)userData;
    int fid = (config && config->fontId < ZC_FONT_COUNT) ? config->fontId : 0;
    float fsz = (config && config->fontSize > 0) ? (float)config->fontSize : 14.0f;
    float base = (s_gl.atlas.base_px_size > 1.0f) ? s_gl.atlas.base_px_size : 34.0f;
    float k = fsz / base;
    float w = 0.0f;
    float lspc = config ? (float)config->letterSpacing : 0.0f;

    if (!s_gl.atlas_rgba) {
        w = (float)text.length * fsz * 0.56f;
        return (Clay_Dimensions){ w, fsz * 1.25f };
    }

    for (int32_t i = 0; i < text.length; ++i) {
        unsigned char c = (unsigned char)text.chars[i];
        if (c < ZC_ATLAS_FIRST_CHAR || c > ZC_ATLAS_LAST_CHAR) c = ' ';
        int gi = c - ZC_ATLAS_FIRST_CHAR;
        w += s_gl.atlas.advance[fid][gi] * k + lspc;
    }
    float lh = (s_gl.atlas.line_h[fid] > 1.0f) ? (s_gl.atlas.line_h[fid] * k) : (fsz * 1.28f);
    return (Clay_Dimensions){ w, lh };
}

static void draw_quad_prog(const gl_prog_t *p, float x0, float y0, float x1, float y1,
                           float u0, float v0, float u1, float v1) {
    const float verts[16] = {
        x0, y0, u0, v0,
        x1, y0, u1, v0,
        x0, y1, u0, v1,
        x1, y1, u1, v1
    };
    glEnableVertexAttribArray((GLuint)p->a_pos);
    glVertexAttribPointer((GLuint)p->a_pos, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), verts);
    if (p->a_uv >= 0) {
        glEnableVertexAttribArray((GLuint)p->a_uv);
        glVertexAttribPointer((GLuint)p->a_uv, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), verts + 2);
    }
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void draw_thick_segment(const gl_prog_t *p, float ax, float ay, float bx, float by, float half_w) {
    float dx = bx - ax;
    float dy = by - ay;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.01f) return;
    float nx = (-dy / len) * half_w;
    float ny = (dx / len) * half_w;
    const float verts[16] = {
        ax + nx, ay + ny, 0.0f, 0.0f,
        ax - nx, ay - ny, 0.0f, 1.0f,
        bx + nx, by + ny, 1.0f, 0.0f,
        bx - nx, by - ny, 1.0f, 1.0f
    };
    glEnableVertexAttribArray((GLuint)p->a_pos);
    glVertexAttribPointer((GLuint)p->a_pos, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), verts);
    if (p->a_uv >= 0) {
        glDisableVertexAttribArray((GLuint)p->a_uv);
    }
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void set_prog_color(const gl_prog_t *p, Clay_Color c) {
    glUniform4f(p->u_color, c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f);
}

bool zc_clay_gles_begin_frame(float clear_r, float clear_g, float clear_b) {
    if (s_gl.display == EGL_NO_DISPLAY || s_gl.surface == EGL_NO_SURFACE || s_gl.context == EGL_NO_CONTEXT) {
        return false;
    }

    pthread_mutex_lock(&s_gl_lock);
    bool resized = s_gl.has_pending_resize;
    if (resized) {
        if (s_gl.pending_w > 0) s_gl.fb_w = s_gl.pending_w;
        if (s_gl.pending_h > 0) s_gl.fb_h = s_gl.pending_h;
        if (s_gl.pending_density > 0.1f) s_gl.density = s_gl.pending_density;
        s_gl.has_pending_resize = false;
    }
    pthread_mutex_unlock(&s_gl_lock);

    EGLint sw = 0, sh = 0;
    eglQuerySurface(s_gl.display, s_gl.surface, EGL_WIDTH, &sw);
    eglQuerySurface(s_gl.display, s_gl.surface, EGL_HEIGHT, &sh);
    if (sw > 0 && sh > 0 && (sw != s_gl.fb_w || sh != s_gl.fb_h)) {
        s_gl.fb_w = sw;
        s_gl.fb_h = sh;
        resized = true;
    }
    if (resized) {
        update_logical_dims();
        if (s_gl.clay_init_done) {
            Clay_SetLayoutDimensions((Clay_Dimensions){ s_gl.logical_w, s_gl.logical_h });
        }
    }

    upload_atlas_tex_locked();

    glViewport(0, 0, s_gl.fb_w, s_gl.fb_h);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(clear_r, clear_g, clear_b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    return true;
}

typedef struct { int x, y, w, h; } gl_scissor_rect_t;

void zc_clay_gles_render_commands(Clay_RenderCommandArray cmds) {
    gl_scissor_rect_t sc_stack[16];
    int sc_top = 0;
    sc_stack[0] = (gl_scissor_rect_t){ 0, 0, s_gl.fb_w, s_gl.fb_h };

    for (int32_t i = 0; i < cmds.length; ++i) {
        Clay_RenderCommand *cmd = Clay_RenderCommandArray_Get(&cmds, i);
        Clay_BoundingBox bb = cmd->boundingBox;

        switch (cmd->commandType) {
            case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
                Clay_RectangleRenderData *rd = &cmd->renderData.rectangle;
                glUseProgram(s_gl.rect_prog.prog);
                glUniform2f(s_gl.rect_prog.u_screen, s_gl.logical_w, s_gl.logical_h);
                glUniform1i(s_gl.rect_prog.u_mode, 0);
                glUniform4f(s_gl.rect_prog.u_rect, bb.x, bb.y, bb.width, bb.height);
                glUniform4f(s_gl.rect_prog.u_radii, rd->cornerRadius.topLeft, rd->cornerRadius.topRight,
                            rd->cornerRadius.bottomRight, rd->cornerRadius.bottomLeft);
                set_prog_color(&s_gl.rect_prog, rd->backgroundColor);
                draw_quad_prog(&s_gl.rect_prog, bb.x, bb.y, bb.x + bb.width, bb.y + bb.height, 0, 0, 1, 1);
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_BORDER: {
                Clay_BorderRenderData *bd = &cmd->renderData.border;
                glUseProgram(s_gl.rect_prog.prog);
                glUniform2f(s_gl.rect_prog.u_screen, s_gl.logical_w, s_gl.logical_h);
                glUniform1i(s_gl.rect_prog.u_mode, 1);
                glUniform4f(s_gl.rect_prog.u_rect, bb.x, bb.y, bb.width, bb.height);
                glUniform4f(s_gl.rect_prog.u_radii, bd->cornerRadius.topLeft, bd->cornerRadius.topRight,
                            bd->cornerRadius.bottomRight, bd->cornerRadius.bottomLeft);
                glUniform4f(s_gl.rect_prog.u_border, (float)bd->width.top, (float)bd->width.right,
                            (float)bd->width.bottom, (float)bd->width.left);
                set_prog_color(&s_gl.rect_prog, bd->color);
                draw_quad_prog(&s_gl.rect_prog, bb.x, bb.y, bb.x + bb.width, bb.y + bb.height, 0, 0, 1, 1);
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_TEXT: {
                if (!s_gl.atlas.uploaded || !s_gl.atlas_tex) break;
                Clay_TextRenderData *td = &cmd->renderData.text;
                int fid = (td->fontId < ZC_FONT_COUNT) ? td->fontId : 0;
                float fsz = (td->fontSize > 0) ? (float)td->fontSize : 14.0f;
                float base = (s_gl.atlas.base_px_size > 1.0f) ? s_gl.atlas.base_px_size : 34.0f;
                float k = fsz / base;
                float cursor_x = bb.x;
                float lh = (s_gl.atlas.line_h[fid] > 1.0f) ? (s_gl.atlas.line_h[fid] * k) : (fsz * 1.28f);
                float y_off = (bb.height - lh) * 0.5f;
                if (y_off < 0.0f) y_off = 0.0f;
                float cursor_y = bb.y + y_off;

                glUseProgram(s_gl.text_prog.prog);
                glUniform2f(s_gl.text_prog.u_screen, s_gl.logical_w, s_gl.logical_h);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, s_gl.atlas_tex);
                glUniform1i(s_gl.text_prog.u_tex, 0);
                set_prog_color(&s_gl.text_prog, td->textColor);

                for (int32_t j = 0; j < td->stringContents.length; ++j) {
                    unsigned char ch = (unsigned char)td->stringContents.chars[j];
                    if (ch < ZC_ATLAS_FIRST_CHAR || ch > ZC_ATLAS_LAST_CHAR) ch = ' ';
                    int gi = ch - ZC_ATLAS_FIRST_CHAR;
                    float gw = s_gl.atlas.gw[fid][gi] * k;
                    float gh = s_gl.atlas.gh[fid][gi] * k;
                    float adv = s_gl.atlas.advance[fid][gi] * k + (float)td->letterSpacing;
                    if (gw > 0.1f && gh > 0.1f && ch != ' ') {
                        draw_quad_prog(&s_gl.text_prog, cursor_x, cursor_y, cursor_x + gw, cursor_y + gh,
                                       s_gl.atlas.u0[fid][gi], s_gl.atlas.v0[fid][gi],
                                       s_gl.atlas.u1[fid][gi], s_gl.atlas.v1[fid][gi]);
                    }
                    cursor_x += adv;
                }
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
                Clay_CustomRenderData *cd = &cmd->renderData.custom;
                uintptr_t tag = (uintptr_t)cd->customData;
                /* 1) Draw checkbox rounded background pill first */
                glUseProgram(s_gl.rect_prog.prog);
                glUniform2f(s_gl.rect_prog.u_screen, s_gl.logical_w, s_gl.logical_h);
                glUniform1i(s_gl.rect_prog.u_mode, 0);
                glUniform4f(s_gl.rect_prog.u_rect, bb.x, bb.y, bb.width, bb.height);
                glUniform4f(s_gl.rect_prog.u_radii, cd->cornerRadius.topLeft, cd->cornerRadius.topRight,
                            cd->cornerRadius.bottomRight, cd->cornerRadius.bottomLeft);
                set_prog_color(&s_gl.rect_prog, cd->backgroundColor);
                draw_quad_prog(&s_gl.rect_prog, bb.x, bb.y, bb.x + bb.width, bb.y + bb.height, 0, 0, 1, 1);

                /* 2) Overlay white checkmark or gray omitted dash using flat solid shader */
                if (tag == 1 || tag == 2) {
                    glUseProgram(s_gl.solid_prog.prog);
                    glUniform2f(s_gl.solid_prog.u_screen, s_gl.logical_w, s_gl.logical_h);
                    if (tag == 1) {
                        set_prog_color(&s_gl.solid_prog, (Clay_Color){ 255, 255, 255, 255 });
                        float x1 = bb.x + bb.width * 0.22f, y1 = bb.y + bb.height * 0.54f;
                        float x2 = bb.x + bb.width * 0.43f, y2 = bb.y + bb.height * 0.76f;
                        float x3 = bb.x + bb.width * 0.80f, y3 = bb.y + bb.height * 0.26f;
                        draw_thick_segment(&s_gl.solid_prog, x1, y1, x2, y2, 1.15f);
                        draw_thick_segment(&s_gl.solid_prog, x2, y2, x3, y3, 1.15f);
                    } else {
                        set_prog_color(&s_gl.solid_prog, (Clay_Color){ 165, 175, 190, 255 });
                        draw_quad_prog(&s_gl.solid_prog,
                                       bb.x + bb.width * 0.22f, bb.y + bb.height * 0.5f - 1.0f,
                                       bb.x + bb.width * 0.78f, bb.y + bb.height * 0.5f + 1.0f,
                                       0, 0, 0, 0);
                    }
                }
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
                float sx = (float)s_gl.fb_w / s_gl.logical_w;
                float sy = (float)s_gl.fb_h / s_gl.logical_h;
                int x0 = (int)floorf(bb.x * sx);
                int x1 = (int)ceilf((bb.x + bb.width) * sx);
                int y1 = s_gl.fb_h - (int)floorf(bb.y * sy);
                int y0 = s_gl.fb_h - (int)ceilf((bb.y + bb.height) * sy);
                gl_scissor_rect_t prev = sc_stack[sc_top];
                int nx0 = (x0 > prev.x) ? x0 : prev.x;
                int ny0 = (y0 > prev.y) ? y0 : prev.y;
                int nx1 = (x1 < prev.x + prev.w) ? x1 : (prev.x + prev.w);
                int ny1 = (y1 < prev.y + prev.h) ? y1 : (prev.y + prev.h);
                if (nx1 < nx0) nx1 = nx0;
                if (ny1 < ny0) ny1 = ny0;
                if (sc_top < 15) sc_top++;
                sc_stack[sc_top] = (gl_scissor_rect_t){ nx0, ny0, nx1 - nx0, ny1 - ny0 };
                glEnable(GL_SCISSOR_TEST);
                glScissor(nx0, ny0, nx1 - nx0, ny1 - ny0);
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END: {
                if (sc_top > 0) sc_top--;
                if (sc_top == 0) {
                    glDisable(GL_SCISSOR_TEST);
                } else {
                    gl_scissor_rect_t cur = sc_stack[sc_top];
                    glScissor(cur.x, cur.y, cur.w, cur.h);
                }
                break;
            }
            default:
                break;
        }
    }
    glDisable(GL_SCISSOR_TEST);
}

void zc_clay_gles_end_frame(void) {
    if (s_gl.display != EGL_NO_DISPLAY && s_gl.surface != EGL_NO_SURFACE) {
        eglSwapBuffers(s_gl.display, s_gl.surface);
    }
}
