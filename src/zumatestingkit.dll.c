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

static void *g_ImageDialogButtonLocked = NULL;

__declspec(dllexport) void __cdecl ZTK_OnRegisterResources(void *res_mgr, void *dialog_button_img)
{
    if (!ZTK_IsActive()) return;

    ztk_log("OnRegisterResources: res_mgr=%p, dialog_button=%p", res_mgr, dialog_button_img);

    /* Construct string "IMAGE_DIALOG_BUTTON_LOCKED" */
    const char *str_name = "IMAGE_DIALOG_BUTTON_LOCKED";
    size_t str_len = strlen(str_name);

    /* Zuma std::string assign function at 0x00408FF0 */
    char str_obj[32];
    memset(str_obj, 0, sizeof(str_obj));
    *(int*)(str_obj + 0x14) = 0;   /* len = 0 */
    *(int*)(str_obj + 0x18) = 15;  /* capacity = 15 (short string buffer in str_obj + 4) */

    typedef void (__thiscall *fn_StrAssign)(void *this_str, const char *s, size_t n);
    fn_StrAssign strAssign = (fn_StrAssign)0x00408FF0;
    strAssign(str_obj, str_name, str_len);

    /* Call ResourceManager::GetImage at 0x0048ACC0 */
    typedef void* (__thiscall *fn_GetImage)(void *res_mgr, void *str_id);
    fn_GetImage getImage = (fn_GetImage)0x0048ACC0;
    void *img = getImage(res_mgr, str_obj);

    /* Free heap buffer if capacity was expanded */
    if (*(int*)(str_obj + 0x18) >= 16) {
        typedef void (__cdecl *fn_Free)(void *p);
        fn_Free free_fn = (fn_Free)0x004E11D0;
        free_fn(*(void**)(str_obj + 4));
    }

    if (img) {
        g_ImageDialogButtonLocked = img;
        ztk_log("Successfully resolved IMAGE_DIALOG_BUTTON_LOCKED at %p", img);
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

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)h; (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        ztk_check_active();
        ztk_init_dev_profile();
        ztk_log("zumatestingkit.dll loaded (Active: %d)", g_active);
    }
    return TRUE;
}
