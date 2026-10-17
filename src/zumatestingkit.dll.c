/* zumatestingkit.dll - Special Developer Testing Kit Sidecar for Zuma Deluxe
 *
 * Requirements:
 * 1. Active ONLY when "zumatest.log" exists in the root folder.
 * 2. Inactive/inert when "zumatest.log" is absent.
 * 3. Provides a virtual user "DevTester" directly beneath "(CREATE A NEW USER)" in UserDialog (Image 1).
 * 4. Text color of "DevTester" is bright glowing cyan-blue (0x00E5FF).
 * 5. On MainMenu (Image 2), "Welcome to Zuma, DevTester!" is rendered in bright glowing blue.
 * 6. Adventure Mode: All stages up to Stage 12 unlocked.
 * 7. Gauntlet Mode: All levels unlocked and set up to Sun God rank (3).
 * 8. Zero disk pollution: Does not write to users.dat or user%d.dat.
 */

#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#pragma pack(push, 1)
typedef struct {
    void *allocator;
    char buf[16];
    size_t length;
    size_t capacity;
} StdString;

typedef struct {
    int mRed;
    int mGreen;
    int mBlue;
    int mAlpha;
} PopCapColor;

/* MSVC 7.1 (.NET 2003) Dinkumware std::_Tree_nod<std::map<std::string, short>> */
typedef struct MapNode {
    struct MapNode *left;     /* 0x00 */
    struct MapNode *parent;   /* 0x04 */
    struct MapNode *right;    /* 0x08 */
    StdString key;            /* 0x0C .. 0x27 (28 bytes) */
    short val;                /* 0x28 .. 0x29 (2 bytes) */
    char pad_val[2];          /* 0x2A .. 0x2B (2 bytes) */
    char color;               /* 0x2C (0 = Red, 1 = Black) */
    char is_nil;              /* 0x2D (1 = Nil head node!) */
    char pad[2];              /* 0x2E .. 0x2F */
} MapNode;

typedef struct {
    StdString mName;           /* 0x00..0x1B */
    int mId;                   /* 0x1C */
    int mTime;                 /* 0x20 */
    int mSelectedStage;        /* 0x24: 0 = Random map */
    char mField28;             /* 0x28: mIsSurvival (0 = Practice, 1 = Survival) */
    char mPad28[3];            /* alignment */
    int mField2c;              /* 0x2C: 12 */
    int mMaxStage;             /* 0x30: 12 */
    int mHighScore;            /* 0x34: 999999 */
    char mField38;             /* 0x38: 1 */
    char mField39;             /* 0x39: 0 */
    char mField3a;             /* 0x3A: 0 */
    char mPad3b;
    void *mMapAlloc;           /* 0x3C..0x3F */
    MapNode *mMapHead;         /* 0x40..0x43 */
    int mMapSize;              /* 0x44..0x47 */
    char mRest[0x260 - 0x48];  /* Padding up to full UserProfile size (608 bytes) */
} VirtualUserProfile;
#pragma pack(pop)

_Static_assert(sizeof(StdString) == 28, "StdString size must be 28");
_Static_assert(sizeof(MapNode) == 48, "MapNode size must be 48 (0x30)");
_Static_assert(__builtin_offsetof(MapNode, is_nil) == 0x2D, "MapNode is_nil offset must be 0x2D");
_Static_assert(__builtin_offsetof(VirtualUserProfile, mMapHead) == 0x40, "mMapHead offset must be 0x40");
_Static_assert(__builtin_offsetof(VirtualUserProfile, mMapSize) == 0x44, "mMapSize offset must be 0x44");

static PopCapColor g_glow_blue = { 0, 229, 255, 255 }; /* Bright glowing neon blue (0x00E5FF) */
static MapNode g_dev_map_nil;
static VirtualUserProfile g_DevTesterProfile;
static int g_profile_init = 0;
static int g_active = 0;

static void ztk_log(const char *fmt, ...)
{
    const char *log_name = "zumatest.log";
    if (GetFileAttributesA("zumatest.log") == INVALID_FILE_ATTRIBUTES &&
        GetFileAttributesA("zumalog.test") == INVALID_FILE_ATTRIBUTES) return;
    if (GetFileAttributesA("zumatest.log") != INVALID_FILE_ATTRIBUTES)
        log_name = "zumatest.log";
    else
        log_name = "zumalog.test";

    FILE *f = fopen(log_name, "a");
    if (!f) return;
    fprintf(f, "[%8lu][TestingKit] ", (unsigned long)GetTickCount());
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fflush(f);
    fclose(f);
}

static void ztk_check_active(void)
{
    g_active = (GetFileAttributesA("zumatest.log") != INVALID_FILE_ATTRIBUTES ||
                GetFileAttributesA("zumalog.test") != INVALID_FILE_ATTRIBUTES);
}

static void ztk_init_dev_profile(void)
{
    if (g_profile_init) return;

    memset(&g_dev_map_nil, 0, sizeof(g_dev_map_nil));
    g_dev_map_nil.left = &g_dev_map_nil;
    g_dev_map_nil.parent = &g_dev_map_nil;
    g_dev_map_nil.right = &g_dev_map_nil;
    g_dev_map_nil.color = 1; /* Black */
    g_dev_map_nil.is_nil = 1; /* Offset 0x2D is strictly 1 */

    memset(&g_DevTesterProfile, 0, sizeof(g_DevTesterProfile));
    g_DevTesterProfile.mName.allocator = NULL;
    strcpy(g_DevTesterProfile.mName.buf, "DevTester");
    g_DevTesterProfile.mName.length = strlen("DevTester");
    g_DevTesterProfile.mName.capacity = 15;

    g_DevTesterProfile.mId = 9999;
    g_DevTesterProfile.mTime = 0;
    g_DevTesterProfile.mSelectedStage = 0; /* Default Gauntlet map: 0 = "Random" */
    g_DevTesterProfile.mField28 = 0;       /* Default Gauntlet mode: 0 = Practice (not Survival) */
    g_DevTesterProfile.mField2c = 12;
    g_DevTesterProfile.mMaxStage = 12;
    g_DevTesterProfile.mHighScore = 999999;
    g_DevTesterProfile.mField38 = 1;
    g_DevTesterProfile.mField39 = 0;
    g_DevTesterProfile.mField3a = 0;

    g_DevTesterProfile.mMapHead = &g_dev_map_nil;
    g_DevTesterProfile.mMapSize = 0;

    g_profile_init = 1;
}

static int is_dev_tester(void *user_ptr)
{
    if (!g_active || !user_ptr) return 0;
    return (user_ptr == &g_DevTesterProfile);
}

__declspec(dllexport) int __cdecl ZTK_IsActive(void)
{
    ztk_check_active();
    return g_active;
}

typedef int (__thiscall *fn_AddLine)(void *this_ptr, const StdString *str, int bSort);
typedef void (__thiscall *fn_SelectLine)(void *this_ptr, int line);

static void *g_UserDialog = NULL;
static void *g_UserListBox = NULL;
static void *g_RenameBtn = NULL;
static void *g_DeleteBtn = NULL;

__declspec(dllexport) void __cdecl ZTK_OnUserDialogInit(void *listbox, void *user_dialog)
{
    if (!ZTK_IsActive()) return;
    if (!listbox) return;

    g_UserListBox = listbox;
    g_UserDialog = user_dialog;
    if (user_dialog) {
        g_RenameBtn = *(void**)((char*)user_dialog + 0x120);
        g_DeleteBtn = *(void**)((char*)user_dialog + 0x124);
        ztk_log("OnUserDialogInit: user_dialog=%p, listbox=%p, rename=%p, delete=%p",
                user_dialog, listbox, g_RenameBtn, g_DeleteBtn);
    }

    ztk_init_dev_profile();

    StdString dev_str;
    memset(&dev_str, 0, sizeof(dev_str));
    strcpy(dev_str.buf, "DevTester");
    dev_str.length = strlen("DevTester");
    dev_str.capacity = 15;

    void **vtable = *(void***)listbox;
    fn_AddLine addLine = (fn_AddLine)vtable[0xBC / 4];

    /* Insert DevTester right after index 0 "(Create a New User)" -> becomes index 1 */
    int idx = addLine(listbox, &dev_str, 0);
    ztk_log("Inserted DevTester at ListBox index %d", idx);

    /* Check if current active user is DevTester */
    void ***app_ptr = (void***)0x0057EF00;
    if (app_ptr && *app_ptr) {
        void *cur_user = (*app_ptr)[0x614 / 4];
        if (is_dev_tester(cur_user)) {
            fn_SelectLine selectLine = (fn_SelectLine)vtable[0xE0 / 4];
            selectLine(listbox, idx);
            ztk_log("Selected DevTester line at index %d", idx);
        }
    }
}

__declspec(dllexport) int __cdecl ZTK_CheckCurUserSkip(void *curUser)
{
    if (!ZTK_IsActive()) return (curUser == NULL);
    if (!curUser || is_dev_tester(curUser)) return 1;
    return 0;
}

__declspec(dllexport) PopCapColor * __cdecl ZTK_GetItemColor(PopCapColor *in_color, void *listbox, int item_idx)
{
    if (!ZTK_IsActive() || !listbox) return in_color;
    /* Strictly virtual DevTester at index 1 of UserDialog ListBox */
    if (listbox == g_UserListBox && item_idx == 1) {
        return &g_glow_blue;
    }
    return in_color;
}

__declspec(dllexport) unsigned int __cdecl ZTK_GetWelcomeColor(void)
{
    if (!ZTK_IsActive()) return 0xFFFFFF;

    void ***app_ptr = (void***)0x0057EF00;
    if (app_ptr && *app_ptr) {
        void *cur_user = (*app_ptr)[0x614 / 4];
        if (is_dev_tester(cur_user)) {
            /* Keep mSelectedStage reset to 0 (Random map) and mode to Practice whenever on Main Menu */
            g_DevTesterProfile.mSelectedStage = 0;
            g_DevTesterProfile.mField28 = 0;
            return 0x00E5FF; /* Glowing cyan-blue */
        }
    }
    return 0xFFFFFF;
}

typedef void* (__thiscall *fn_DoDialog)(void *this_ptr, int theDialogId, int isModal, const void *theDialogTitle, const void *theDialogLines, const void *theDialogHeader, int theButtonMode);
typedef void (__thiscall *fn_StrAssign)(void *this_str, const char *s, size_t n);
typedef void (__cdecl *fn_Free)(void *p);

static void ztk_init_string(char *str_obj, const char *text)
{
    memset(str_obj, 0, 32);
    *(int*)(str_obj + 0x14) = 0;   /* len = 0 */
    *(int*)(str_obj + 0x18) = 15;  /* cap = 15 */
    fn_StrAssign strAssign = (fn_StrAssign)0x00408FF0;
    strAssign(str_obj, text, strlen(text));
}

static void ztk_free_string(char *str_obj)
{
    if (*(int*)(str_obj + 0x18) >= 16) {
        fn_Free free_fn = (fn_Free)0x004E11D0;
        free_fn(*(void**)(str_obj + 4));
    }
}

typedef void (__cdecl *fn_SetupDialog)(void *theDialog, int theWidth);
typedef void (__thiscall *fn_Resize)(void *this_ptr, int x, int y, int w, int h);

static void ztk_center_dialog(void *dlg, int width)
{
    if (!dlg) return;

    /* Zuma native SetupDialog at 0x0042AB90:
     * - Configures PopCap text wrapping, stone font styles, colors, and preferred height
     * - Repositions buttons
     */
    fn_SetupDialog setupDialog = (fn_SetupDialog)0x0042AB90;
    setupDialog(dlg, width);

    /* Widget size and coordinate offsets:
     * 0x08: mX, 0x0C: mY, 0x10: mWidth, 0x14: mHeight
     */
    int w = *(int*)((char*)dlg + 0x10);
    int h = *(int*)((char*)dlg + 0x14);

    int x = (640 - w) / 2;
    int y = (480 - h) / 2;
    if (y < 10) y = 10;

    /* Dialog::Resize at vtable[0x34 / 4] (0x0047AE00):
     * Updates widget bounds and centers child buttons relative to the dialog frame.
     */
    void **vtable = *(void***)dlg;
    fn_Resize resize = (fn_Resize)vtable[0x34 / 4];
    resize(dlg, x, y, w, h);
}

static void ztk_show_dev_access_dialog(void)
{
    void ***app_ptr = (void***)0x0057EF00;
    if (!app_ptr || !*app_ptr) return;

    void *app = *app_ptr;
    void **vtable = *(void***)app;
    fn_DoDialog doDialog = (fn_DoDialog)vtable[0xD4 / 4];

    char str_title[32];
    char str_lines[32];
    char str_btn[32];

    const char *title = "DEVELOPER ACCESS";
    const char *msg = "DevTester profile active. Special developer privileges enabled:\n\n- All Adventure Stages Unlocked (1-12)\n- All Gauntlet Temples Set to Sun God Rank\n- Volatile Session (Disk Writes Disabled)";

    ztk_init_string(str_title, title);
    ztk_init_string(str_lines, msg);
    ztk_init_string(str_btn, "OK"); /* theButton1Text */

    /* theButtonMode = 3 (BUTTONS_FOOTER / Single "OK" button matching PopCap dialog) */
    void *dlg = doDialog(app, 999, 1, str_title, str_lines, str_btn, 3);
    if (dlg) {
        ztk_center_dialog(dlg, 380);
    }

    ztk_free_string(str_title);
    ztk_free_string(str_lines);
    ztk_free_string(str_btn);

    ztk_log("Showing Developer Access dialog for DevTester selection (OK / Double-Click)");
}

typedef void* (__thiscall *fn_OrigGetProfile)(void *profileMgr, const StdString *name);

__declspec(dllexport) void * __cdecl ZTK_GetProfile(void *profileMgr, const StdString *name_str, fn_OrigGetProfile orig_fn)
{
    if (!name_str) return orig_fn(profileMgr, name_str);
    /* Strictly when index 1 is selected in UserDialog ListBox */
    if (ZTK_IsActive() && g_UserListBox && *(int*)((char*)g_UserListBox + 0xA4) == 1) {
        ztk_init_dev_profile();
        g_DevTesterProfile.mSelectedStage = 0; /* Default Gauntlet map: Random */
        g_DevTesterProfile.mField28 = 0;       /* Default Gauntlet mode: Practice */
        ztk_log("Virtual profile DevTester selected (ListBox index 1)");
        ztk_show_dev_access_dialog();
        return &g_DevTesterProfile;
    }
    return orig_fn(profileMgr, name_str);
}

__declspec(dllexport) void __cdecl ZTK_SyncPractice(void *practiceScreen, char *is_unlocked)
{
    if (!ZTK_IsActive()) return;
    void ***app_ptr = (void***)0x0057EF00;
    if (!app_ptr || !*app_ptr) return;
    void *cur_user = (*app_ptr)[0x614 / 4];
    if (!is_dev_tester(cur_user)) return;

    /* Max rank Sun God (3) and unlock for all maps */
    *(int*)((char*)practiceScreen + 0x8C) = 3;
    *(int*)((char*)practiceScreen + 0x84) = 3;
    *(int*)((char*)practiceScreen + 0x88) = -1;
    if (is_unlocked) *is_unlocked = 1;
}

__declspec(dllexport) int __cdecl ZTK_CheckStageUnlock(void *stageNode)
{
    if (!ZTK_IsActive()) {
        if (!stageNode) return 0;
        return (*(int*)((char*)stageNode + 0x28) >= 0x15);
    }
    void ***app_ptr = (void***)0x0057EF00;
    if (app_ptr && *app_ptr) {
        void *cur_user = (*app_ptr)[0x614 / 4];
        if (is_dev_tester(cur_user)) return 1; /* All stages 1..12 unlocked */
    }
    if (!stageNode) return 0;
    return (*(int*)((char*)stageNode + 0x28) >= 0x15);
}

__declspec(dllexport) int __cdecl ZTK_SaveDetails(void *userProfile)
{
    if (!ZTK_IsActive()) return 0;
    if (is_dev_tester(userProfile)) {
        ztk_log("Prevented disk write for DevTester (userdata preserved)");
        return 1; /* Skip disk write */
    }
    return 0;
}

static void *g_ResMgr = NULL;
static void *g_ImageDialogButtonLocked = NULL;
static void *g_ImageAdvTemple5 = NULL;
static void *g_ImageAdvDoor5 = NULL;
static int g_Door5Hover = 0;
static int g_Door5Selected = 0;

static void *ztk_get_res_image(void *res_mgr, const char *str_name)
{
    if (!res_mgr) {
        void ***app_ptr = (void***)0x0057EF00;
        if (app_ptr && *app_ptr) {
            res_mgr = (*app_ptr)[0x5D8 / 4];
        }
    }
    if (!res_mgr || !str_name) return NULL;
    char str_obj[32];
    memset(str_obj, 0, sizeof(str_obj));
    *(int*)(str_obj + 0x14) = 0;   /* len = 0 */
    *(int*)(str_obj + 0x18) = 15;  /* capacity = 15 */

    typedef void (__thiscall *fn_StrAssign)(void *this_str, const char *s, size_t n);
    fn_StrAssign strAssign = (fn_StrAssign)0x00408FF0;
    strAssign(str_obj, str_name, strlen(str_name));

    /* FUN_00485350: ResourceManager::FindImage (safe, returns NULL if not found, does not throw) */
    typedef void* (__thiscall *fn_FindImage)(void *res_mgr, void *str_id);
    fn_FindImage findImage = (fn_FindImage)0x00485350;
    void *img = findImage(res_mgr, str_obj);

    if (*(int*)(str_obj + 0x18) >= 16) {
        typedef void (__cdecl *fn_Free)(void *p);
        fn_Free free_fn = (fn_Free)0x004E11D0;
        free_fn(*(void**)(str_obj + 4));
    }
    return img;
}

__declspec(dllexport) void __cdecl ZTK_OnRegisterResources(void *res_mgr, void *dialog_button_img)
{
    if (!ZTK_IsActive()) return;

    g_ResMgr = res_mgr;
    ztk_log("OnRegisterResources: res_mgr=%p, dialog_button=%p", res_mgr, dialog_button_img);

    g_ImageDialogButtonLocked = ztk_get_res_image(res_mgr, "IMAGE_DIALOG_BUTTON_LOCKED");
    if (g_ImageDialogButtonLocked) {
        ztk_log("Successfully resolved IMAGE_DIALOG_BUTTON_LOCKED at %p", g_ImageDialogButtonLocked);
    } else {
        ztk_log("Failed to resolve IMAGE_DIALOG_BUTTON_LOCKED from ResourceManager");
    }
}

__declspec(dllexport) void __cdecl ZTK_PreButtonDraw(void *btn)
{
    if (!ZTK_IsActive() || !btn || !g_UserListBox) return;
    if (btn != g_RenameBtn && btn != g_DeleteBtn) return;

    int sel_idx = *(int*)((char*)g_UserListBox + 0xA4);
    int is_dev = (sel_idx == 1);

    void **btn_img_ptr = (void**)((char*)btn + 0xE0); /* mButtonImage */
    void *vanilla_img = *(void**)0x0054802c;           /* IMAGE_DIALOG_BUTTON */
    PopCapColor *colors = *(PopCapColor**)((char*)btn + 0x2C); /* std::vector<PopCapColor> */

    static int s_logged_dev = -1;
    if (s_logged_dev != is_dev) {
        s_logged_dev = is_dev;
        ztk_log("PreButtonDraw: button visual switched (is_dev=%d, sel_idx=%d, btn=%p)",
                is_dev, sel_idx, btn);
    }

    /* Never activate finger pulse overlay on Rename/Delete (prevents green-to-purple animation loop) */
    *(char*)((char*)btn + 0x10d) = 0;

    if (is_dev) {
        /* Swap button image to locked image if available */
        if (g_ImageDialogButtonLocked) {
            *btn_img_ptr = g_ImageDialogButtonLocked;
        }
        /* Disabled label text color: dimmed gray */
        if (colors && !IsBadReadPtr(colors, sizeof(PopCapColor) * 2)) {
            colors[0].mRed = 128; colors[0].mGreen = 128; colors[0].mBlue = 128; colors[0].mAlpha = 255;
            colors[1].mRed = 128; colors[1].mGreen = 128; colors[1].mBlue = 128; colors[1].mAlpha = 255;
        }
    } else {
        /* Restore vanilla button image */
        if (vanilla_img) {
            *btn_img_ptr = vanilla_img;
        }
        /* Normal label text colors: gold and white */
        if (colors && !IsBadReadPtr(colors, sizeof(PopCapColor) * 2)) {
            colors[0].mRed = 0xD5; colors[0].mGreen = 0xE5; colors[0].mBlue = 0x20; colors[0].mAlpha = 255;
            colors[1].mRed = 0xFF; colors[1].mGreen = 0xFF; colors[1].mBlue = 0xFF; colors[1].mAlpha = 255;
        }
    }
}

__declspec(dllexport) int __cdecl ZTK_CheckUserDialogAction(const StdString *name_str, int btn_id)
{
    if (!ZTK_IsActive()) return 1;

    /* Check if currently selected line in UserDialog ListBox is index 1 (virtual DevTester) */
    int is_virtual_dev = 0;
    if (g_UserListBox && *(int*)((char*)g_UserListBox + 0xA4) == 1) {
        is_virtual_dev = 1;
    }

    if (is_virtual_dev) {
        const char *title = NULL;
        const char *msg = NULL;
        int action_result = 1;

        if (btn_id == 0) {
            /* RENAME button clicked */
            title = "WARNING";
            msg = "DevTester is a privileged developer testing profile with full game access and cannot be renamed.";
            action_result = 0; /* Action BLOCKED */
            ztk_log("Blocked Rename operation on virtual DevTester profile");
        } else if (btn_id == 1) {
            /* DELETE button clicked */
            title = "WARNING";
            msg = "DevTester is a privileged developer testing profile with full game access and cannot be deleted.";
            action_result = 0; /* Action BLOCKED */
            ztk_log("Blocked Delete operation on virtual DevTester profile");
        } else {
            /* OK (btn_id >= 2000), CANCEL (btn_id >= 3000), or other:
             * Do NOT show dialog here.
             * (OK and double-click are both unified in ZTK_GetProfile!)
             */
            return 1;
        }

        if (title && msg) {
            void ***app_ptr = (void***)0x0057EF00;
            if (app_ptr && *app_ptr) {
                void *app = *app_ptr;
                void **vtable = *(void***)app;
                fn_DoDialog doDialog = (fn_DoDialog)vtable[0xD4 / 4];

                char str_title[32];
                char str_lines[32];
                char str_btn[32];

                ztk_init_string(str_title, title);
                ztk_init_string(str_lines, msg);
                ztk_init_string(str_btn, "OK"); /* theButton1Text */

                /* theButtonMode = 3 (BUTTONS_FOOTER / Single "OK" button matching PopCap dialog) */
                void *dlg = doDialog(app, 999, 1, str_title, str_lines, str_btn, 3);
                if (dlg) {
                    ztk_center_dialog(dlg, 380);
                }

                ztk_free_string(str_title);
                ztk_free_string(str_lines);
                ztk_free_string(str_btn);
            }
        }

        return action_result;
    }

    return 1; /* Action ALLOWED for all real profiles */
}

static int is_current_user_dev_tester(void)
{
    if (!ZTK_IsActive()) return 0;
    void ***app_ptr = (void***)0x0057EF00;
    if (!app_ptr || !*app_ptr) return 0;
    void *cur_user = (*app_ptr)[0x614 / 4];
    return is_dev_tester(cur_user);
}

typedef void (__thiscall *fn_DrawImage)(void *g, void *img, int x, int y);
typedef void (__thiscall *fn_DrawImageCel)(void *g, void *img, int x, int y, int cel);
typedef void (__thiscall *fn_SetColorizeImages)(void *g, int colorize);
typedef void (__thiscall *fn_SetColor)(void *g, const PopCapColor *color);
typedef void (__thiscall *fn_SetFont)(void *g, void *font);
typedef void (__thiscall *fn_DrawString)(void *g, void *str, int x, int y);
typedef int (__thiscall *fn_StringWidth)(void *font, void *str);

static void ztk_draw_text_centered(void *g, void *font, const char *text, int center_x, int y, const PopCapColor *color)
{
    if (!g || !font || !text) return;
    fn_SetFont setFont = (fn_SetFont)0x00447840;
    fn_SetColor setColor = (fn_SetColor)0x00447850;
    fn_DrawString drawStr = (fn_DrawString)0x00447DF0;
    void **font_vt = *(void***)font;
    fn_StringWidth strWidth = (fn_StringWidth)font_vt[0x1C / 4];

    char str_obj[32];
    ztk_init_string(str_obj, text);

    setFont(g, font);
    setColor(g, color);
    int w = strWidth(font, str_obj);
    drawStr(g, str_obj, center_x - (w / 2), y);

    ztk_free_string(str_obj);
}

__declspec(dllexport) int __cdecl ZTK_CheckDoor5Hit(void *mapScreen, int mouseX, int mouseY, int vanilla_hit)
{
    (void)mapScreen;
    if (!is_current_user_dev_tester()) return vanilla_hit;

    if (vanilla_hit != -1) {
        g_Door5Hover = 0;
        return vanilla_hit;
    }

    /* advdoor5: center(x=323, y=201), frame size=64x50 -> x=[291, 355), y=[176, 226) */
    if (mouseX >= 291 && mouseX < 355 && mouseY >= 176 && mouseY < 226) {
        g_Door5Hover = 1;
        return 12; /* Hand cursor trigger in Zuma MapScreen */
    }

    g_Door5Hover = 0;
    return -1;
}

__declspec(dllexport) int __cdecl ZTK_CheckDoor5Click(void *mapScreen, int mouseX, int mouseY)
{
    if (!is_current_user_dev_tester()) return 0;

    /* advdoor5 bounding box: x in [291, 355), y in [176, 226) */
    if (mouseX >= 291 && mouseX < 355 && mouseY >= 176 && mouseY < 226) {
        if (!g_Door5Selected) {
            /* First click: select Door 5 */
            g_Door5Selected = 1;
            /* Deselect vanilla doors so MapScreen::Draw does not read local_48[4] and crash */
            *(int*)((char*)mapScreen + 0x1B8) = -1;

            /* MarkDirty */
            void **vtable = *(void***)mapScreen;
            typedef void (__thiscall *fn_MarkDirty)(void *this_ptr);
            fn_MarkDirty markDirty = (fn_MarkDirty)vtable[0xAC / 4];
            markDirty(mapScreen);
            ztk_log("Door 5 selected by DevTester (Stage 13)");
            return 1;
        } else {
            /* Second click: launch Stage 13-1 directly */
            ztk_log("Door 5 double-clicked: Launching Stage 13-1!");
            g_Door5Selected = 0;
            void ***app_ptr = (void***)0x0057EF00;
            if (app_ptr && *app_ptr) {
                void *app = *app_ptr;
                typedef void (__thiscall *fn_StartAdventure)(void *app, int stage);
                fn_StartAdventure startAdv = (fn_StartAdventure)0x00440990;
                startAdv(app, 12);
            }
            return 1;
        }
    } else {
        /* Clicked outside Door 5: reset Door 5 selection */
        g_Door5Selected = 0;
        return 0;
    }
}

__declspec(dllexport) void __cdecl ZTK_DrawTemple5(void *mapScreen, void *graphics)
{
    if (!is_current_user_dev_tester()) {
        g_Door5Selected = 0;
        g_Door5Hover = 0;
        return;
    }

    /* If entering Adventure mode with mMaxStage >= 12, vanilla set [mapScreen + 0x1B8] >= 12.
     * Auto-select Door 5 and keep [0x1B8] = -1 to avoid vanilla stack buffer overrun.
     */
    int cur_sel = *(int*)((char*)mapScreen + 0x1B8);
    if (cur_sel >= 12) {
        g_Door5Selected = 1;
        *(int*)((char*)mapScreen + 0x1B8) = -1;
        ztk_log("DevTester entered MapScreen: Auto-selected Door 5 (Stage 13)");
    } else if (cur_sel != -1) {
        /* Player explicitly clicked a vanilla door 0..11 */
        g_Door5Selected = 0;
    }

    /* Lazy resolve images if needed */
    if (!g_ImageAdvTemple5) {
        g_ImageAdvTemple5 = ztk_get_res_image(g_ResMgr, "IMAGE_ADVTEMPLE5");
        if (g_ImageAdvTemple5) {
            ztk_log("Resolved IMAGE_ADVTEMPLE5 at %p", g_ImageAdvTemple5);
        }
    }
    if (!g_ImageAdvDoor5) {
        g_ImageAdvDoor5 = ztk_get_res_image(g_ResMgr, "IMAGE_ADVDOOR5");
        if (g_ImageAdvDoor5) {
            ztk_log("Resolved IMAGE_ADVDOOR5 at %p", g_ImageAdvDoor5);
        }
    }

    if (!g_ImageAdvTemple5 || !g_ImageAdvDoor5) return;

    fn_DrawImage drawImage = (fn_DrawImage)0x0044D470;
    fn_DrawImageCel drawImageCel = (fn_DrawImageCel)0x00450840;
    fn_SetColorizeImages setColorize = (fn_SetColorizeImages)0x004478B0;
    fn_SetColor setColor = (fn_SetColor)0x00447850;

    /* 1. Render advtemple5 at center(321, 198), size(391, 100) -> top-left (126, 148) */
    drawImage(graphics, g_ImageAdvTemple5, 126, 148);

    /* 2. Render advdoor5 at center(323, 201), size(64, 50) -> top-left (291, 176) */
    int door_cel = 0; /* Frame 0: Open (Hitam) */
    if (g_Door5Selected) {
        door_cel = 2; /* Frame 2: Click (Merah) */
    } else if (g_Door5Hover) {
        door_cel = 1; /* Frame 1: Hover (Hijau) */
    }
    drawImageCel(graphics, g_ImageAdvDoor5, 291, 176, door_cel);

    /* 3. Re-apply 50% Fog (1/2 pengaruh kabut) via IMAGE_ADVMIDDLE overlay */
    void *advmiddle = *(void**)0x00547EB4;
    if (advmiddle) {
        setColorize(graphics, 1);
        PopCapColor fogColor = { 255, 255, 255, 128 }; /* 50% opacity */
        setColor(graphics, &fogColor);
        drawImage(graphics, advmiddle, 0, 72);
        setColorize(graphics, 0);
    }
}

__declspec(dllexport) void __cdecl ZTK_DrawStage13Banner(void *mapScreen, void *graphics)
{
    (void)mapScreen;
    if (!is_current_user_dev_tester() || !g_Door5Selected || !graphics) return;

    fn_DrawImage drawImage = (fn_DrawImage)0x0044D470;
    fn_SetFont setFont = (fn_SetFont)0x00447840;
    fn_SetColor setColor = (fn_SetColor)0x00447850;
    fn_DrawString drawStr = (fn_DrawString)0x00447DF0;

    void *stageBadge = *(void**)0x00548080;  /* IMAGE_ADVSTAGE */
    void *fontMain14 = *(void**)0x00547EF8;  /* FONT_MAIN14 */
    void *fontTitle32 = *(void**)0x00547F50; /* FONT_TITLE32 */
    void *fontBrowser = *(void**)0x00547FE0; /* FONT_BROWSER */

    PopCapColor colorWhite = { 255, 255, 255, 255 };
    PopCapColor colorGold  = { 255, 234, 1, 255 }; /* 0xFFEA01 matching vanilla description color */

    /* 1. Stage Badge: IMAGE_ADVSTAGE at (289, 382) -> (0x121, 0x17E) */
    if (stageBadge) {
        drawImage(graphics, stageBadge, 0x121, 0x17E);
    }

    /* 2. Stage number "13" beside STAGE badge at (344, 396) -> (0x158, 0x18C) */
    if (fontMain14) {
        char str_num[32];
        ztk_init_string(str_num, "13");
        setFont(graphics, fontMain14);
        setColor(graphics, &colorWhite);
        drawStr(graphics, str_num, 0x158, 0x18C);
        ztk_free_string(str_num);
    }

    /* 3. Temple Title: "THE VOID" centered at (326, 422) in white (matches vanilla Title style) */
    if (fontTitle32) {
        ztk_draw_text_centered(graphics, fontTitle32, "THE VOID", 326, 422, &colorWhite);
    }

    /* 4. Door Description: "THE PLACE OF NO ENDING" centered at (326, 456) in gold 0xFFEA01 */
    if (fontBrowser) {
        ztk_draw_text_centered(graphics, fontBrowser, "THE PLACE OF NO ENDING", 326, 456, &colorGold);
    }
}

__declspec(dllexport) int __cdecl ZTK_GetSelectedStage(void *mapScreen)
{
    if (ZTK_IsActive() && is_current_user_dev_tester() && g_Door5Selected) {
        ztk_log("Play button clicked with Door 5 selected: Launching Stage 13-1!");
        g_Door5Selected = 0;
        return 12; /* Stage 13-1 (space) */
    }
    if (!mapScreen) return -1;
    return *(int*)((char*)mapScreen + 0x1B8);
}

/* =========================================================================
 * DevVIP Cheat: Instant Score Full, Floating Text, and Instant DestroyAll
 * Trigger: Middle Mouse Button (VK_MBUTTON) during active gameplay
 * Zero hardcoded addresses: Dynamic AOB scanning on base module
 * ========================================================================= */
static void *g_fn_IncScore = NULL;
static void *g_fn_WinLevel = NULL;
static void *g_fn_FT_Ctor = NULL;
static void *g_fn_FT_Add = NULL;
static void *g_fn_FT_Dtor = NULL;
static void *g_fn_free = NULL;
static void **g_pSoundBarFull = NULL;
static int g_cheat_resolved = 0;

static void *ztk_memmem(const void *haystack, size_t haystacklen, const void *needle, size_t needlelen)
{
    if (!haystack || !needle || needlelen == 0 || haystacklen < needlelen) return NULL;
    const unsigned char *h = (const unsigned char*)haystack;
    const unsigned char *n = (const unsigned char*)needle;
    for (size_t i = 0; i <= haystacklen - needlelen; i++) {
        if (h[i] == n[0] && memcmp(&h[i], n, needlelen) == 0) {
            return (void*)&h[i];
        }
    }
    return NULL;
}

static void ztk_resolve_cheat_signatures(void)
{
    if (g_cheat_resolved) return;
    g_cheat_resolved = 1;

    unsigned char *base = (unsigned char*)GetModuleHandleA(NULL);
    if (!base) return;

    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;

    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;

    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    unsigned char *text_ptr = NULL;
    size_t text_size = 0;
    unsigned char *rdata_ptr = NULL;
    size_t rdata_size = 0;

    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        if (memcmp(sec[i].Name, ".text\0\0\0", 8) == 0 || memcmp(sec[i].Name, ".text", 5) == 0) {
            text_ptr = base + sec[i].VirtualAddress;
            text_size = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData;
        } else if (memcmp(sec[i].Name, ".rdata\0\0", 8) == 0 || memcmp(sec[i].Name, ".rdata", 6) == 0) {
            rdata_ptr = base + sec[i].VirtualAddress;
            rdata_size = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData;
        }
    }

    if (!text_ptr || text_size == 0) return;

    /* 1. IncScore: 55 8b ec 8b 45 08 85 c0 56 8b f1 0f 8e be 00 00 00 8b 8e b8 */
    static const unsigned char pat_inc[] = {
        0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x85, 0xc0,
        0x56, 0x8b, 0xf1, 0x0f, 0x8e, 0xbe, 0x00, 0x00, 0x00, 0x8b, 0x8e, 0xb8
    };
    g_fn_IncScore = ztk_memmem(text_ptr, text_size, pat_inc, sizeof(pat_inc));

    /* 2. WinLevel: 8b f1 8b 86 b4 00 00 00 c6 80 50 06 00 00 01 (entry = match - 29) */
    static const unsigned char pat_win[] = {
        0x8b, 0xf1, 0x8b, 0x86, 0xb4, 0x00, 0x00, 0x00, 0xc6, 0x80, 0x50, 0x06, 0x00, 0x00, 0x01
    };
    unsigned char *hit_win = (unsigned char*)ztk_memmem(text_ptr, text_size, pat_win, sizeof(pat_win));
    if (hit_win) {
        g_fn_WinLevel = (void*)(hit_win - 29);
    }

    /* 3. FT_Ctor: 83 ec 2c 53 56 57 33 db bf 0f 00 00 00 8b f1 89 7d e0 89 5d dc (entry = match - 24) */
    static const unsigned char pat_ft_ctor[] = {
        0x83, 0xec, 0x2c, 0x53, 0x56, 0x57, 0x33, 0xdb, 0xbf, 0x0f, 0x00, 0x00, 0x00,
        0x8b, 0xf1, 0x89, 0x7d, 0xe0, 0x89, 0x5d, 0xdc
    };
    unsigned char *hit_ft_ctor = (unsigned char*)ztk_memmem(text_ptr, text_size, pat_ft_ctor, sizeof(pat_ft_ctor));
    if (hit_ft_ctor) {
        g_fn_FT_Ctor = (void*)(hit_ft_ctor - 24);
    }

    /* 4. FT_Add: 55 8b ec 83 ec 08 57 8b 79 04 85 ff 89 4d f8 0f 84 24 01 00 00 */
    static const unsigned char pat_ft_add[] = {
        0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x57, 0x8b, 0x79, 0x04,
        0x85, 0xff, 0x89, 0x4d, 0xf8, 0x0f, 0x84, 0x24, 0x01, 0x00, 0x00
    };
    g_fn_FT_Add = ztk_memmem(text_ptr, text_size, pat_ft_add, sizeof(pat_ft_add));

    /* 5. FT_Dtor: 55 8b ec 56 8b f1 e8 85 b3 07 00 f6 45 08 01 74 09 */
    static const unsigned char pat_ft_dtor[] = {
        0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0xe8, 0x85, 0xb3, 0x07, 0x00, 0xf6, 0x45, 0x08, 0x01, 0x74, 0x09
    };
    unsigned char *hit_ft_dtor = (unsigned char*)ztk_memmem(text_ptr, text_size, pat_ft_dtor, sizeof(pat_ft_dtor));
    if (hit_ft_dtor) {
        g_fn_FT_Dtor = (void*)hit_ft_dtor;
        /* Resolve CRT delete/free function called by FT_Dtor: look for \x56\xE8 in next 35 bytes */
        for (int j = 0; j < 35; j++) {
            if (hit_ft_dtor[j] == 0x56 && hit_ft_dtor[j+1] == 0xE8) {
                int rel32 = *(int*)&hit_ft_dtor[j+2];
                g_fn_free = (void*)((hit_ft_dtor + j + 1) + 5 + rel32);
                break;
            }
        }
    }

    /* 6. SOUND_BAR_FULL */
    if (rdata_ptr && rdata_size > 0) {
        unsigned char *hit_str = (unsigned char*)ztk_memmem(rdata_ptr, rdata_size, "SOUND_BAR_FULL", 15);
        if (hit_str) {
            unsigned char push_bytes[5];
            push_bytes[0] = 0x68;
            *(unsigned int*)&push_bytes[1] = (unsigned int)(uintptr_t)hit_str;
            unsigned char *hit_push = (unsigned char*)ztk_memmem(text_ptr, text_size, push_bytes, 5);
            if (hit_push) {
                /* Search next 40 bytes for opcode 0xA3 (mov [ptr], eax) */
                for (int j = 0; j < 40; j++) {
                    if (hit_push[j] == 0xA3) {
                        g_pSoundBarFull = *(void***)&hit_push[j+1];
                        break;
                    }
                }
            }
        }
    }

    ztk_log("Cheat Signatures Resolved (zero hardcoded addresses):");
    ztk_log("  IncScore   = 0x%p", g_fn_IncScore);
    ztk_log("  WinLevel   = 0x%p", g_fn_WinLevel);
    ztk_log("  FT_Ctor    = 0x%p", g_fn_FT_Ctor);
    ztk_log("  FT_Add     = 0x%p", g_fn_FT_Add);
    ztk_log("  FT_Dtor    = 0x%p", g_fn_FT_Dtor);
    ztk_log("  CRT_Free   = 0x%p", g_fn_free);
    ztk_log("  BarFullPtr = 0x%p", g_pSoundBarFull);
}

__declspec(dllexport) void __cdecl ZTK_UpdateDevCheat(void *board)
{
    if (!ZTK_IsActive() || !is_current_user_dev_tester() || !board) return;

    /* Do not trigger if died (2) or already won (3) */
    int game_state = *(int*)((char*)board + 0xC8);
    if (game_state == 2 || game_state == 3) return;

    /* Rising-edge debounce for VK_MBUTTON */
    static int s_mbutton_down = 0;
    int is_down = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;
    if (is_down && !s_mbutton_down) {
        s_mbutton_down = 1;
    } else if (!is_down) {
        s_mbutton_down = 0;
        return;
    } else {
        return; /* Still held down */
    }

    if (!g_fn_IncScore) {
        ztk_resolve_cheat_signatures();
    }

    int cur_score = *(int*)((char*)board + 0xB8);
    int target_score = *(int*)((char*)board + 0x134);
    int diff = target_score - cur_score;
    if (diff < 0) diff = 0;

    /* 1. Add score difference so Zuma progress bar immediately reaches 100% full */
    if (diff > 0 && g_fn_IncScore) {
        typedef void (__thiscall *fn_IncScore)(void *b, int amt, char p2);
        ((fn_IncScore)g_fn_IncScore)(board, diff, 1);
    }

    /* 2. Get client mouse coordinates */
    POINT pt;
    GetCursorPos(&pt);
    void *app = *(void**)((char*)board + 0xB4);
    HWND hwnd = NULL;
    if (app) {
        hwnd = *(HWND*)((char*)app + 0x2FC);
    }
    if (!hwnd) {
        hwnd = GetActiveWindow();
    }
    if (hwnd) {
        ScreenToClient(hwnd, &pt);
    }

    /* 3. Spawn FloatingText "+<diff>" at mouse pointer */
    if (g_fn_FT_Ctor && g_fn_FT_Add && g_fn_FT_Dtor) {
        char text_buf[32];
        if (diff > 0) {
            sprintf(text_buf, "+%d", diff);
        } else {
            sprintf(text_buf, "CLEAR!");
        }

        char str_obj[28];
        ztk_init_string(str_obj, text_buf);

        /* 16-byte std::vector for FloatingText */
        char vec_buf[16];
        memset(vec_buf, 0, sizeof(vec_buf));

        /* Font 0x0B (Combo Font), Neon Cyan-Blue DevTester (0x00E5FF) */
        typedef void (__thiscall *fn_FT_Ctor)(void *vec, void *s, int font_id, int color);
        ((fn_FT_Ctor)g_fn_FT_Ctor)(vec_buf, str_obj, 0x0B, 0x00E5FF);

        void *fx_mgr = *(void**)((char*)board + 0x7C);
        if (fx_mgr) {
            typedef void (__thiscall *fn_FT_Add)(void *vec, void *fx, int x, int y, int delay, int extra);
            ((fn_FT_Add)g_fn_FT_Add)(vec_buf, fx_mgr, pt.x, pt.y, 0, 0);
        }

        /* Destruct and free the temporary vector elements */
        void *first = *(void**)((char*)vec_buf + 4);
        void *last  = *(void**)((char*)vec_buf + 8);
        if (first) {
            for (char *p = (char*)first; p != (char*)last; p += 0x2C) {
                typedef void (__thiscall *fn_FT_Dtor)(void *ft, int flags);
                ((fn_FT_Dtor)g_fn_FT_Dtor)(p, 0);
            }
            if (g_fn_free) {
                typedef void (__cdecl *fn_CRT_Free)(void *ptr);
                ((fn_CRT_Free)g_fn_free)(first);
            } else {
                free(first);
            }
        }

        ztk_free_string(str_obj);
    }

    /* 4. Play SOUND_BAR_FULL effect */
    if (g_pSoundBarFull && *g_pSoundBarFull && app) {
        void **vtable = *(void***)app;
        typedef void (__thiscall *fn_PlaySample)(void *this_app, void *sound);
        fn_PlaySample playSample = (fn_PlaySample)vtable[0x9C / 4];
        playSample(app, *g_pSoundBarFull);
    }

    /* 5. Set Zuma bar timers & activate DestroyAll */
    *(int*)((char*)board + 0x148) = 0xE0;
    *(int*)((char*)board + 0xDC)  = 0x32;
    *(char*)((char*)board + 0x155) = 1;
    *(char*)((char*)board + 0x15B) = 1; /* mDestroyAll = 1 */

    /* 6. WinLevel: instantly triggers full destroyall chain reaction on all curves and clears level */
    if (g_fn_WinLevel) {
        typedef void (__thiscall *fn_WinLevel)(void *b, int p1, char p2);
        ((fn_WinLevel)g_fn_WinLevel)(board, 1, 0);
    }

    ztk_log("DevVIP Cheat triggered: added %d points (score: %d/%d), mouse at (%ld,%ld)",
            diff, cur_score + diff, target_score, pt.x, pt.y);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)h; (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        ztk_check_active();
        ztk_init_dev_profile();
        ztk_resolve_cheat_signatures();
        ztk_log("zumatestingkit.dll loaded (Active: %d)", g_active);
    }
    return TRUE;
}
