#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#define CLAY_IMPLEMENTATION
#include "clay.h"
#include "zc_clay_ui.h"
#include "zc_pe_patcher.h"
#include "zc_resource.h"
#include "zc_config.h"
#include "zc_menu.h"
#include "zc_update.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <dwmapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

zc_ui_state_t g_ui_state;

static uint8_t s_clay_arena_mem[16 * 1024 * 1024];
static bool s_clay_init_done = false;
static HDC s_measure_dc = NULL;

/* ZuPather Theme Color Definitions */
static const zc_theme_colors_t s_theme_dark = {
    .workspace_bg        = RGB(28, 31, 37),    /* Neutral charcoal */
    .card_bg             = RGB(28, 32, 40),    /* Dark slate card */
    .card_border         = RGB(55, 62, 75),    /* Card border */
    .bar_bg              = RGB(22, 24, 28),    /* ZuPather Darker Top Bar / Menu Bar / Dialog BG */
    .bar_border          = RGB(44, 48, 56),    /* ZuPather 1px Menu Bar Border */
    .btn_bg              = RGB(36, 40, 48),    /* Button surface */
    .btn_bg_pressed      = RGB(20, 22, 27),    /* Button pressed */
    .btn_border          = RGB(62, 69, 82),    /* Button outline */
    .btn_text            = RGB(222, 226, 235),
    .text_primary        = RGB(222, 226, 235),
    .text_secondary      = RGB(160, 168, 182),
    .text_accent_blue    = RGB(97, 175, 239),  /* ZuPather Cyan-Blue */
    .text_accent_green   = RGB(152, 195, 121), /* ZuPather Lime-Green */
    .text_accent_red     = RGB(224, 108, 117), /* ZuPather Soft Red */
    .text_dim            = RGB(110, 118, 132)
};

static const zc_theme_colors_t s_theme_light = {
    .workspace_bg        = RGB(238, 240, 244),
    .card_bg             = RGB(255, 255, 255),
    .card_border         = RGB(215, 220, 230),
    .bar_bg              = RGB(225, 228, 234), /* ZuPather Light Top Bar / Menu Bar / Dialog BG */
    .bar_border          = RGB(180, 185, 195), /* ZuPather 1px Menu Bar Border */
    .btn_bg              = RGB(255, 255, 255),
    .btn_bg_pressed      = RGB(218, 222, 230),
    .btn_border          = RGB(175, 182, 194),
    .btn_text            = RGB(32, 36, 44),
    .text_primary        = RGB(32, 36, 44),
    .text_secondary      = RGB(85, 92, 105),
    .text_accent_blue    = RGB(24, 90, 175),
    .text_accent_green   = RGB(22, 125, 50),
    .text_accent_red     = RGB(185, 45, 40),
    .text_dim            = RGB(115, 122, 135)
};

const zc_theme_colors_t *zc_get_theme(void) {
    return (g_ui_state.theme == ZC_THEME_DARK) ? &s_theme_dark : &s_theme_light;
}

static const zc_theme_colors_t *get_theme(void) {
    return zc_get_theme();
}

/* Metadata Definition for all 124 Patch Components */
const zc_comp_meta_t g_comp_metas[ZC_COMP_COUNT] = {
    { "zumadllchecker.dll", "modules/", 0, ZC_COMP_TYPE_CORE, false, -1,
      "Core DLL Checker - Validates integrity and prerequisites for all loaded sidecars." },
    { "zumaextracolor.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, true, -1,
      "11-Ball Color Expansion Module - Enables 5 extra ball colors and corresponding powerups." },
    { "zumaextrapath.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, true, -1,
      "Extra Path Track Engine - Unlocks multi-track and custom path curve loading." },
    { "zumapriolayer.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, false, -1,
      "Priority Layer Rendering - Fixes ball z-order sorting under tunnels and custom cutouts." },
    { "zumacustommap.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, false, -1,
      "Custom Map Handler - Dispatches custom level IDs and background graphics." },
    { "zumacplxcredit.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, false, -1,
      "Compleluxe Credits Screen - Replaces original credits screen with Compleluxe mod info." },
    { "zumatestingkit.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, false, -1,
      "Testing & Diagnostics Kit - Enables in-game debugging overlay, hotkeys, and metrics." },
    { "zumadisplay.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, false, -1,
      "Display Subsystem - Manages borderless fullscreen, aspect ratio scaling, and centering." },
    { "zumareshandler.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, false, -1,
      "Resolution Handler - Loads high-resolution scaled assets from imagescustomres/." },
    { "zumapathattr.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, false, -1,
      "Path Attribute Extension - Extends curve parameters and stage speed coefficients." },
    { "zumawebpbg.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, true, -1,
      "WebP Background Decoder - Enables high-fidelity lossy/lossless WebP stage backgrounds." },
    { "zumawebpsprite.dll", "modules/", 0, ZC_COMP_TYPE_OPTIONAL, true, -1,
      "WebP Sprite Decoder - Enables hardware-accelerated animated and static WebP sprites." },
    { "layout.xml", "properties/", 1, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 8,
      "Child of zumareshandler.dll - Core UI Layout coordinates for custom resolution & stage select." },
    { "resources_extra.xml", "properties/", 1, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 1,
      "Child of zumaextracolor.dll & zumatestingkit.dll - Defines XML resources for extra balls, powerups, locked buttons, and stages." },
    { "baBallBlack.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Black expansion ball sphere 30-frame animation." },
    { "baBallCream.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Cream expansion ball sphere 30-frame animation." },
    { "baBallCyan.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Cyan expansion ball sphere 30-frame animation." },
    { "baBallNavy.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Navy expansion ball sphere 30-frame animation." },
    { "baBallOrange.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Orange expansion ball sphere 30-frame animation." },
    { "baDotz_extra.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Frog shooter 12-ball indicator back dots strip." },
    { "baAccuracyBlack.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Accuracy powerup for Black balls." },
    { "baAccuracyCream.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Accuracy powerup for Cream balls." },
    { "baAccuracyCyan.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Accuracy powerup for Cyan balls." },
    { "baAccuracyNavy.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Accuracy powerup for Navy balls." },
    { "baAccuracyOrange.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Accuracy powerup for Orange balls." },
    { "baBackwardsBlack.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Backwards powerup for Black balls." },
    { "baBackwardsCream.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Backwards powerup for Cream balls." },
    { "baBackwardsCyan.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Backwards powerup for Cyan balls." },
    { "baBackwardsNavy.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Backwards powerup for Navy balls." },
    { "baBackwardsOrange.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Backwards powerup for Orange balls." },
    { "baBombBlack.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Bomb explosion powerup for Black balls." },
    { "baBombCream.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Bomb explosion powerup for Cream balls." },
    { "baBombCyan.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Bomb explosion powerup for Cyan balls." },
    { "baBombNavy.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Bomb explosion powerup for Navy balls." },
    { "baBombOrange.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Bomb explosion powerup for Orange balls." },
    { "baLightBlack.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Lighting / Precision powerup for Black balls." },
    { "baLightCream.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Lighting / Precision powerup for Cream balls." },
    { "baLightCyan.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Lighting / Precision powerup for Cyan balls." },
    { "baLightNavy.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Lighting / Precision powerup for Navy balls." },
    { "baLightOrange.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Lighting / Precision powerup for Orange balls." },
    { "baSlowBlack.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Slow-down powerup for Black balls." },
    { "baSlowCream.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Slow-down powerup for Cream balls." },
    { "baSlowCyan.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Slow-down powerup for Cyan balls." },
    { "baSlowNavy.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Slow-down powerup for Navy balls." },
    { "baSlowOrange.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Slow-down powerup for Orange balls." },
    { "advdoor5.jpg & _advdoor5.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 6,
      "Child of zumatestingkit.dll - Temple 5 Stage door frame and mask." },
    { "advtemple5.jpg & _advtemple5.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 6,
      "Child of zumatestingkit.dll - Temple 5 island map graphic and mask." },
    { "advtemple5_tut.jpg", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 6,
      "Child of zumatestingkit.dll - Temple 5 tutorial dialog preview banner." },
    { "DialogButtonLocked.jpg & _Dialogbuttonlocked.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 6,
      "Child of zumatestingkit.dll - Locked stage button graphic and mask." },
    { "helpback_dev.jpg", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 6,
      "Child of zumatestingkit.dll - Developer help modal background frame." },
    { "helpfront_dev.jpg & _helpfront_dev.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 6,
      "Child of zumatestingkit.dll - Developer help modal foreground controls." },
    { "tut_mouse_m.jpg & tut_mouse_m_.jpg", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 6,
      "Child of zumatestingkit.dll - Middle mouse click tutorial diagram." },
    { "tut_mouse_r.jpg & tut_mouse_r_.jpg", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, 6,
      "Child of zumatestingkit.dll - Right mouse click tutorial diagram." },
    { "outscreen.jpg", "images/", 2, ZC_COMP_TYPE_OPTIONAL, false, -1,
      "Optional Asset - Widescreen background pillarbox border overlay image." },
    { "_mmeyemask.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Eye Alpha Mask." },
    { "_mmsunglow.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Sun Glow Backdrop Overlay." },
    { "advback.jpg & _advback.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure Mode Island Screen Backdrop." },
    { "advdoor1a.jpg & _advdoor1a.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 1 Door A Graphic & Alpha Mask." },
    { "advdoor1b.jpg & _advdoor1b.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 1 Door B Graphic & Alpha Mask." },
    { "advdoor1c.jpg & _advdoor1c.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 1 Door C Graphic & Alpha Mask." },
    { "advdoor2a.jpg & _advdoor2a.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 2 Door A Graphic & Alpha Mask." },
    { "advdoor2b.jpg & _advdoor2b.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 2 Door B Graphic & Alpha Mask." },
    { "advdoor2c.jpg & _advdoor2c.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 2 Door C Graphic & Alpha Mask." },
    { "advdoor3a.jpg & _advdoor3a.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 3 Door A Graphic & Alpha Mask." },
    { "advdoor3b.jpg & _advdoor3b.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 3 Door B Graphic & Alpha Mask." },
    { "advdoor3c.jpg & _advdoor3c.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 3 Door C Graphic & Alpha Mask." },
    { "advdoor4a.jpg & _advdoor4a.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 4 Door A Graphic & Alpha Mask." },
    { "advdoor4b.jpg & _advdoor4b.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 4 Door B Graphic & Alpha Mask." },
    { "advdoor4c.jpg & _advdoor4c.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 4 Door C Graphic & Alpha Mask." },
    { "advdoor5.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 5 Door Graphic." },
    { "advhighscore.gif & _advhighscore.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure High Score Plate & Mask." },
    { "advmainmenubutton.jpg & _advmainmenubutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure Main Menu Button & Mask." },
    { "advmiddle.jpg & _advmiddle.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure Mode Center Map Panel & Mask." },
    { "advplaybutton.jpg & _advplaybutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure Play Button & Mask." },
    { "advsky.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure Mode Sky Backdrop Graphic." },
    { "advstage.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure Stage Marker Graphic." },
    { "advtemple1.jpg & _advtemple1.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 1 Map Graphic & Alpha Mask." },
    { "advtemple2.jpg & _advtemple2.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 2 Map Graphic & Alpha Mask." },
    { "advtemple2v.jpg & _advtemple2v.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 2 Variation Map & Alpha Mask." },
    { "advtemple3.jpg & _advtemple3.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 3 Map Graphic & Alpha Mask." },
    { "advtemple3v.jpg & _advtemple3v.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 3 Variation Map & Alpha Mask." },
    { "advtemple4.jpg & _advtemple4.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 4 Map Graphic & Alpha Mask." },
    { "advtemple5.jpg & _advtemple5.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 5 Map Graphic & Alpha Mask." },
    { "advtemple5_tut.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Temple 5 Tutorial Dialog Preview Banner." },
    { "advtitle.jpg & _advtitle.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure Mode Title Header & Mask." },
    { "gauntbackbutton.jpg & _gauntbackbutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Back Button & Mask." },
    { "gauntdoor1.jpg & _gauntdoor1.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Door 1 Graphic & Mask." },
    { "gauntdoor2.jpg & _gauntdoor2.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Door 2 Graphic & Mask." },
    { "gauntdoor3.jpg & _gauntdoor3.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Door 3 Graphic & Mask." },
    { "gauntdoor4.jpg & _gauntdoor4.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Door 4 Graphic & Mask." },
    { "gaunteaglegem.gif & _gaunteaglegem.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Eagle Gem Badge & Mask." },
    { "gaunthighscore.gif & _gaunthighscore.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet High Score Plate & Mask." },
    { "gauntjaguargem.gif & _gauntjaguargem.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Jaguar Gem Badge & Mask." },
    { "gauntmainmenubutton.jpg & _gauntmainmenubutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Main Menu Button & Mask." },
    { "gauntnextbutton.jpg & _gauntnextbutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Next Button & Mask." },
    { "gauntplaybutton.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Play Button Graphic." },
    { "gauntpracticebutton.jpg & _gauntpracticebutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Practice Button & Mask." },
    { "gauntscreen.jpg & _gauntscreen.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Screen Frame & Alpha Mask." },
    { "gauntsky.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Sky Backdrop Graphic." },
    { "gauntsungem.gif & _gauntsungem.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Sun Gem Badge & Mask." },
    { "gauntsurvivalbutton.jpg & _gauntsurvivalbutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Survival Button & Mask." },
    { "gaunttitle.gif & _gaunttitle.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Gauntlet Mode Title Banner & Mask." },
    { "happyending.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Adventure Victory Ending Screen Graphic." },
    { "helpback.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Help Screen Background Frame Graphic." },
    { "helpback_dev.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Developer Help Modal Background Frame." },
    { "helpfront.jpg & _helpfront.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Help Screen Foreground Controls & Mask." },
    { "helpfront_dev.jpg & _helpfront_dev.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Developer Help Foreground Controls & Mask." },
    { "loaderbar.gif & _loaderbar.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Widescreen Scaled Loading Progress Bar." },
    { "loadingscreen.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Widescreen Scaled Loading Splash Screen." },
    { "menubar.jpg & _menubar.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Procedural Seamless Widescreen Menubar." },
    { "mmarcadebutton.jpg & _mmarcadebutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Adventure Mode Button & Mask." },
    { "mmeyeleft.gif & _mmeyeleft.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Frog Left Eye Animation & Mask." },
    { "mmeyeright.gif & _mmeyeright.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Frog Right Eye Animation & Mask." },
    { "mmgauntletbutton.jpg & _mmgauntletbutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Gauntlet Mode Button & Mask." },
    { "mmhat.jpg & _mmhat.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Hat Overlay & Alpha Mask." },
    { "mmmoregamesbutton.jpg & _mmmoregamesbutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu More Games Button & Mask." },
    { "mmoptionsbutton.jpg & _mmoptionsbutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Options Button & Mask." },
    { "mmquitbutton.jpg & _mmquitbutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Quit Game Button & Mask." },
    { "mmscreen.jpg & _mmscreen.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Background Plate & Alpha Mask." },
    { "mmsky.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Sky Backdrop Graphic." },
    { "mmsun.gif & _mmsun.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Main Menu Rotating Sun Animation & Mask." },
    { "moregamesbutton.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - More Games Dialog Button Graphic." },
    { "moregamesscreen.jpg & _moregamesscreen.gif", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - More Games Modal Screen & Alpha Mask." },
    { "nebula1.jpg", "imagescustomres/", 3, ZC_COMP_TYPE_DEPENDENT_VISUAL, false, 8,
      "Child of zumareshandler.dll - Space / Cosmos Secret Backdrop Graphic." },
    { "baBallBrown.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Brown expansion ball sphere 30-frame animation." },
    { "baAccuracyBrown.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Accuracy powerup for Brown balls." },
    { "baBackwardsBrown.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Backwards powerup for Brown balls." },
    { "baBombBrown.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Bomb explosion powerup for Brown balls." },
    { "baLightBrown.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Lighting / Precision powerup for Brown balls." },
    { "baSlowBrown.gif", "images/", 2, ZC_COMP_TYPE_DEPENDENT_CRITICAL, true, 1,
      "Child of zumaextracolor.dll - Slow-down powerup for Brown balls." },
};

#define ZC_COMP_CAT_COUNT 5

static const struct {
    const char *title;
    int start_idx;
    int count;
} s_comp_cats[ZC_COMP_CAT_COUNT] = {
    { "modules/ (Sidecar Native Dynamic Libraries)", 0, 12 },
    { "properties/ (XML Game Definitions)", 12, 2 },
    { "images/ (UI & Gameplay Graphics)", 14, 40 },
    { "imagescustomres/ (Widescreen Scaled Graphics)", 54, 70 },
    { "images/ (12th Color Brown Expansion Assets)", 124, 6 }
};

/* UI Click and Interactive Regions */
static RECT s_rc_toolbar;
static RECT s_rc_seg_patch_only;
static RECT s_rc_seg_full_game;

static RECT s_rc_btn_theme;
static RECT s_rc_input_dir;
static RECT s_rc_btn_browse;
static RECT s_rc_badge_status;

static RECT s_rc_combo_res;
static RECT s_rc_input_w;
static RECT s_rc_lbl_x;
static RECT s_rc_input_h;

static RECT s_rc_combo_spheres;

static RECT s_rc_btn_comp_check_all;
static RECT s_rc_btn_comp_desel_all;
static RECT s_rc_comp_box;
static RECT s_rc_comp_scroll_track;
static RECT s_rc_comp_scroll_thumb;
static RECT s_rc_comp_items[ZC_COMP_COUNT];
static RECT s_rc_comp_cat_headers[ZC_COMP_CAT_COUNT];
static RECT s_rc_comp_cat_all[ZC_COMP_CAT_COUNT];
static RECT s_rc_comp_cat_none[ZC_COMP_CAT_COUNT];
static RECT s_rc_comp_tooltip;
static bool s_is_dragging_comp_scroll = false;
static int  s_drag_comp_start_y = 0;
static int  s_drag_comp_start_scroll = 0;

static inline bool zc_ui_is_comp_omitted(int idx) {
    if (idx < 0 || idx >= ZC_COMP_COUNT) return false;
    if (g_ui_state.is_lite && g_comp_metas[idx].omitted_in_lite) return true;
    if (g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480 && g_comp_metas[idx].category == 3) return true;
    return false;
}

static COLORREF zc_get_comp_color(zc_comp_type_t type, bool is_omitted, bool is_dark) {
    if (is_omitted) {
        return is_dark ? RGB(120, 130, 145) : RGB(140, 148, 160);
    }
    switch (type) {
        case ZC_COMP_TYPE_CORE:
            return is_dark ? RGB(56, 152, 255) : RGB(24, 110, 210);
        case ZC_COMP_TYPE_DEPENDENT_CRITICAL:
            return is_dark ? RGB(245, 140, 30) : RGB(220, 110, 10);
        case ZC_COMP_TYPE_DEPENDENT_VISUAL:
            return is_dark ? RGB(235, 195, 35) : RGB(200, 160, 10);
        case ZC_COMP_TYPE_OPTIONAL:
        default:
            return is_dark ? RGB(46, 194, 126) : RGB(30, 150, 90);
    }
}

static int zc_comp_get_total_content_h(void) {
    int item_h = 20;
    int cat_h = 20;
    int bottom_pad = 24;
    return (4 * cat_h) + (ZC_COMP_COUNT * item_h) + bottom_pad;
}

static int zc_comp_get_max_scroll(void) {
    int box_h = s_rc_comp_box.bottom - s_rc_comp_box.top;
    int total_h = zc_comp_get_total_content_h();
    int max_s = total_h - (box_h - 4);
    return (max_s > 0) ? max_s : 0;
}

static RECT s_rc_menu_res_items[3];
static RECT s_rc_menu_sph_items[2];

static RECT s_rc_btn_patch;
static RECT s_rc_btn_restore;
static RECT s_rc_btn_launch;
static RECT s_rc_log_card;
static RECT s_rc_scroll_track;
static RECT s_rc_scroll_thumb;

static void zc_sync_res_preset_auto(void) {
    if (g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480) {
        g_ui_state.res_preset = ZC_RES_PRESET_640x480;
        for (int i = 54; i < 54 + 70; ++i) {
            g_ui_state.comp_checked[i] = false;
        }
    } else if (g_ui_state.custom_w == 1200 && g_ui_state.custom_h == 675) {
        g_ui_state.res_preset = ZC_RES_PRESET_1200x675;
    } else {
        g_ui_state.res_preset = ZC_RES_PRESET_CUSTOM;
    }
}

static void zc_commit_custom_res_edit(void) {
    bool was_640 = (g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480);
    if (g_ui_state.editing_custom_w) {
        int val = atoi(g_ui_state.edit_buf);
        if (val < 480) val = 480;
        g_ui_state.custom_w = val;
        zc_sync_res_preset_auto();
        g_ui_state.editing_custom_w = false;
    } else if (g_ui_state.editing_custom_h) {
        int val = atoi(g_ui_state.edit_buf);
        if (val < 320) val = 320;
        g_ui_state.custom_h = val;
        zc_sync_res_preset_auto();
        g_ui_state.editing_custom_h = false;
    }
    bool is_640 = (g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480);
    if (was_640 && !is_640 && !g_ui_state.is_lite) {
        for (int i = 54; i < 54 + 70; ++i) {
            g_ui_state.comp_checked[i] = true;
        }
    }
}

static bool pt_in_rc(const RECT *rc, int x, int y) {
    return (x >= rc->left && x <= rc->right && y >= rc->top && y <= rc->bottom);
}

static RECT zc_get_clay_rect(Clay_ElementId id) {
    Clay_ElementData d = Clay_GetElementData(id);
    if (d.found) {
        return (RECT){
            (int)d.boundingBox.x,
            (int)d.boundingBox.y,
            (int)(d.boundingBox.x + d.boundingBox.width),
            (int)(d.boundingBox.y + d.boundingBox.height)
        };
    }
    return (RECT){ 0, 0, 0, 0 };
}

/* Clay Text Measurement Callback */
static Clay_Dimensions clay_measure_text_cb(Clay_StringSlice text, Clay_TextElementConfig *config, void *userData) {
    HDC hdc = (HDC)userData;
    bool rel = false;
    if (!hdc) {
        if (!s_measure_dc) s_measure_dc = CreateCompatibleDC(NULL);
        hdc = s_measure_dc;
    }
    if (!hdc) {
        hdc = GetDC(NULL);
        rel = true;
    }

    HFONT font = g_ui_state.font_primary_regular;
    if (config->fontId == 1) font = g_ui_state.font_primary_bold;
    else if (config->fontId == 2) font = g_ui_state.font_title_bold;
    else if (config->fontId == 3) font = g_ui_state.font_mono_regular;
    else if (config->fontId == 4) font = g_ui_state.font_mono_bold;

    if (!font) font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    HFONT old = (HFONT)SelectObject(hdc, font);
    RECT rc = {0, 0, 0, 0};
    DrawTextA(hdc, text.chars, text.length, &rc, DT_CALCRECT | DT_NOPREFIX | DT_SINGLELINE);
    SelectObject(hdc, old);

    if (rel) ReleaseDC(NULL, hdc);
    return (Clay_Dimensions){ (float)(rc.right - rc.left), (float)(rc.bottom - rc.top) };
}

static void clay_error_cb(Clay_ErrorData err) {
    char buf[512];
    snprintf(buf, sizeof(buf), "[Clay Error] %.*s\n", (int)err.errorText.length, err.errorText.chars);
    OutputDebugStringA(buf);
}

/* Process-Private Embedded Font Loader */
static void load_font_from_rcdata(int res_id, int slot) {
    size_t sz = 0;
    const void *ptr = zc_resource_get_bytes(res_id, &sz);
    if (!ptr || sz == 0) return;
    DWORD num_fonts = 0;
    HANDLE h = AddFontMemResourceEx((PVOID)ptr, (DWORD)sz, NULL, &num_fonts);
    if (h) {
        g_ui_state.font_mem_handles[slot] = h;
    }
}

static void init_embedded_fonts(void) {
    load_font_from_rcdata(IDR_FONT_ATKINSON_REGULAR, 0);
    load_font_from_rcdata(IDR_FONT_ATKINSON_BOLD, 1);
    load_font_from_rcdata(IDR_FONT_JETBRAINS_REGULAR, 2);
    load_font_from_rcdata(IDR_FONT_JETBRAINS_BOLD, 3);

    g_ui_state.font_primary_regular = CreateFontA(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, "Atkinson Hyperlegible");
    g_ui_state.font_primary_bold    = CreateFontA(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, "Atkinson Hyperlegible");
    g_ui_state.font_title_bold      = CreateFontA(-18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, "Atkinson Hyperlegible");
    g_ui_state.font_mono_regular    = CreateFontA(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        FIXED_PITCH | FF_MODERN, "JetBrains Mono");
    g_ui_state.font_mono_bold       = CreateFontA(-12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        FIXED_PITCH | FF_MODERN, "JetBrains Mono");

    if (!g_ui_state.font_primary_regular) g_ui_state.font_primary_regular = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    if (!g_ui_state.font_primary_bold)    g_ui_state.font_primary_bold    = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    if (!g_ui_state.font_title_bold)      g_ui_state.font_title_bold      = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    if (!g_ui_state.font_mono_regular)    g_ui_state.font_mono_regular    = (HFONT)GetStockObject(SYSTEM_FIXED_FONT);
    if (!g_ui_state.font_mono_bold)       g_ui_state.font_mono_bold       = (HFONT)GetStockObject(SYSTEM_FIXED_FONT);
}

void zc_ui_set_theme(zc_theme_t theme) {
    static bool s_in_ui_set_theme = false;
    if (s_in_ui_set_theme) return;
    s_in_ui_set_theme = true;

    g_ui_state.theme = theme;
    bool is_dark = (theme == ZC_THEME_DARK);

    if (g_ui_state.hwnd && IsWindow(g_ui_state.hwnd)) {
        update_window_theme_attributes(g_ui_state.hwnd, is_dark);
        InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    }

    s_in_ui_set_theme = false;
}

static void refresh_zuma_status(void) {
    char exe[MAX_PATH] = "Zuma.exe";
    g_ui_state.is_valid_dir = zc_is_valid_zuma_dir(g_ui_state.zuma_dir, exe, sizeof(exe));
    if (g_ui_state.is_valid_dir) {
        strncpy(g_ui_state.zuma_exe_name, exe, sizeof(g_ui_state.zuma_exe_name) - 1);
        g_ui_state.is_patched = zc_is_already_patched(g_ui_state.zuma_dir);
    } else {
        g_ui_state.is_patched = false;
    }
}

static void auto_detect_zuma_dir(void) {
    // 1. Highest Priority: The folder where ZuCompleluxe.exe itself is located
    char app_dir[MAX_PATH] = {0};
    if (GetModuleFileNameA(NULL, app_dir, sizeof(app_dir)) > 0) {
        char *last_slash = strrchr(app_dir, '\\');
        if (last_slash) *last_slash = '\0';

        char detected_exe[MAX_PATH] = {0};
        if (zc_is_valid_zuma_dir(app_dir, detected_exe, sizeof(detected_exe))) {
            strncpy(g_ui_state.zuma_dir, app_dir, sizeof(g_ui_state.zuma_dir) - 1);
            strncpy(g_ui_state.zuma_exe_name, detected_exe, sizeof(g_ui_state.zuma_exe_name) - 1);
            refresh_zuma_status();
            return;
        }
    }

    // 2. Second Priority: Current working directory
    char cur[MAX_PATH];
    GetCurrentDirectoryA(sizeof(cur), cur);
    char detected_exe[MAX_PATH] = {0};
    if (zc_is_valid_zuma_dir(cur, detected_exe, sizeof(detected_exe))) {
        strncpy(g_ui_state.zuma_dir, cur, sizeof(g_ui_state.zuma_dir) - 1);
        strncpy(g_ui_state.zuma_exe_name, detected_exe, sizeof(g_ui_state.zuma_exe_name) - 1);
        refresh_zuma_status();
        return;
    }

    // 3. Third Priority: Parent directory (e.g. if patcher is in a tools/ or patch/ subdirectory)
    if (app_dir[0]) {
        char parent_dir[MAX_PATH];
        strncpy(parent_dir, app_dir, sizeof(parent_dir) - 1);
        char *p_slash = strrchr(parent_dir, '\\');
        if (p_slash) {
            *p_slash = '\0';
            if (zc_is_valid_zuma_dir(parent_dir, detected_exe, sizeof(detected_exe))) {
                strncpy(g_ui_state.zuma_dir, parent_dir, sizeof(g_ui_state.zuma_dir) - 1);
                strncpy(g_ui_state.zuma_exe_name, detected_exe, sizeof(g_ui_state.zuma_exe_name) - 1);
                refresh_zuma_status();
                return;
            }
        }
    }

    // 4. Candidate installations
    const char *candidates[] = {
        "D:\\Files\\Project\\Reverse Engineer\\Test Clean Game",
        "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Zuma Deluxe",
        "C:\\Program Files\\Steam\\steamapps\\common\\Zuma Deluxe",
        "D:\\SteamLibrary\\steamapps\\common\\Zuma Deluxe",
        "E:\\SteamLibrary\\steamapps\\common\\Zuma Deluxe",
        "C:\\Program Files (x86)\\PopCap Games\\Zuma Deluxe",
        "C:\\Program Files\\PopCap Games\\Zuma Deluxe"
    };

    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        if (zc_is_valid_zuma_dir(candidates[i], detected_exe, sizeof(detected_exe))) {
            strncpy(g_ui_state.zuma_dir, candidates[i], sizeof(g_ui_state.zuma_dir) - 1);
            strncpy(g_ui_state.zuma_exe_name, detected_exe, sizeof(g_ui_state.zuma_exe_name) - 1);
            refresh_zuma_status();
            return;
        }
    }

    // Fallback: default to current directory or app directory
    strncpy(g_ui_state.zuma_dir, app_dir[0] ? app_dir : cur, sizeof(g_ui_state.zuma_dir) - 1);
    refresh_zuma_status();
}

bool zc_ui_init(HWND hwnd, bool is_lite) {
    memset(&g_ui_state, 0, sizeof(g_ui_state));
    g_ui_state.hwnd = hwnd;
    g_ui_state.is_lite = is_lite;

    load_zc_config(is_lite);
    bool init_dark = (g_zc_theme_pref == ZC_THEME_PREF_SYSTEM)
        ? is_system_dark_mode()
        : (g_zc_theme_pref == ZC_THEME_PREF_DARK);
    g_ui_state.theme = init_dark ? ZC_THEME_DARK : ZC_THEME_LIGHT;

    g_ui_state.official_spheres = true;
    if (g_ui_state.full_game_mode) {
        g_ui_state.res_preset = is_lite ? ZC_RES_PRESET_640x480 : ZC_RES_PRESET_1200x675;
        g_ui_state.custom_w = is_lite ? 640 : 1200;
        g_ui_state.custom_h = is_lite ? 480 : 675;
    } else {
        g_ui_state.res_preset = ZC_RES_PRESET_640x480;
        g_ui_state.custom_w = 640;
        g_ui_state.custom_h = 480;
    }
    g_ui_state.window_w = 780;
    g_ui_state.window_h = 730;
    if (hwnd && IsWindow(hwnd)) {
        RECT rc;
        if (GetClientRect(hwnd, &rc) && rc.right > rc.left && rc.bottom > rc.top) {
            g_ui_state.window_w = rc.right - rc.left;
            g_ui_state.window_h = rc.bottom - rc.top;
        }
    }
    snprintf(g_ui_state.status_text, sizeof(g_ui_state.status_text), "Ready.");

    g_ui_state.comp_hovered_idx = -1;
    g_ui_state.comp_scroll_y = 0;
    for (int i = 0; i < ZC_COMP_COUNT; ++i) {
        if (zc_ui_is_comp_omitted(i)) {
            g_ui_state.comp_checked[i] = false;
        } else {
            g_ui_state.comp_checked[i] = true;
        }
    }

    init_embedded_fonts();

    if (!s_clay_init_done) {
        Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(sizeof(s_clay_arena_mem), s_clay_arena_mem);
        Clay_Dimensions dim = { (float)g_ui_state.window_w, (float)g_ui_state.window_h };
        Clay_ErrorHandler err = { clay_error_cb, NULL };
        Clay_Initialize(arena, dim, err);
        Clay_SetMeasureTextFunction(clay_measure_text_cb, NULL);
        s_clay_init_done = true;
    }

    zc_ui_set_theme(g_ui_state.theme);
    g_ui_state.log_vis_lines = 14;
    auto_detect_zuma_dir();

    zc_ui_log("ZuCompleluxe v0.7 initialized.");
    char init_buf[160];
    snprintf(init_buf, sizeof(init_buf), "Target Folder: %s [%s]",
             g_ui_state.zuma_dir, g_ui_state.is_valid_dir ? (g_ui_state.is_patched ? "Patched" : "Ready") : "Invalid Directory");
    zc_ui_log(init_buf);

    return true;
}

void zc_ui_cleanup(void) {
    if (g_ui_state.font_primary_regular) DeleteObject(g_ui_state.font_primary_regular);
    if (g_ui_state.font_primary_bold)    DeleteObject(g_ui_state.font_primary_bold);
    if (g_ui_state.font_title_bold)      DeleteObject(g_ui_state.font_title_bold);
    if (g_ui_state.font_mono_regular)    DeleteObject(g_ui_state.font_mono_regular);
    if (g_ui_state.font_mono_bold)       DeleteObject(g_ui_state.font_mono_bold);

    for (int i = 0; i < 4; ++i) {
        if (g_ui_state.font_mem_handles[i]) {
            RemoveFontMemResourceEx(g_ui_state.font_mem_handles[i]);
            g_ui_state.font_mem_handles[i] = NULL;
        }
    }

    if (g_ui_state.mem_bmp) DeleteObject(g_ui_state.mem_bmp);
    if (g_ui_state.mem_dc)  DeleteDC(g_ui_state.mem_dc);
    if (s_measure_dc)       DeleteDC(s_measure_dc);
}

void zc_ui_set_dimensions(int width, int height) {
    g_ui_state.window_w = width;
    g_ui_state.window_h = height;
    Clay_SetLayoutDimensions((Clay_Dimensions){ (float)width, (float)height });
}

void zc_ui_set_mouse(int x, int y, bool is_down) {
    g_ui_state.mouse_x = x;
    g_ui_state.mouse_y = y;
    g_ui_state.mouse_down = is_down;
    Clay_SetPointerState((Clay_Vector2){ (float)x, (float)y }, is_down);

    if (!is_down) {
        if (s_is_dragging_comp_scroll) {
            s_is_dragging_comp_scroll = false;
            ReleaseCapture();
        }
        if (g_ui_state.is_dragging_scroll) {
            g_ui_state.is_dragging_scroll = false;
            ReleaseCapture();
        }
    }

    if (g_ui_state.is_dragging_scroll) {
        int track_h = s_rc_scroll_track.bottom - s_rc_scroll_track.top;
        if (track_h > 30) {
            int dy = y - g_ui_state.drag_start_y;
            float scroll_ratio = (float)dy / (float)track_h;
            int vis = g_ui_state.log_vis_lines > 0 ? g_ui_state.log_vis_lines : 14;
            int max_scroll = g_ui_state.log_count - vis;
            if (max_scroll < 0) max_scroll = 0;
            int new_scroll = g_ui_state.drag_start_scroll + (int)(scroll_ratio * max_scroll);
            if (new_scroll < 0) new_scroll = 0;
            if (new_scroll > max_scroll) new_scroll = max_scroll;
            g_ui_state.log_scroll = new_scroll;
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        }
    }

    if (s_is_dragging_comp_scroll) {
        int track_h = s_rc_comp_scroll_track.bottom - s_rc_comp_scroll_track.top;
        if (track_h > 20) {
            int dy = y - s_drag_comp_start_y;
            float scroll_ratio = (float)dy / (float)track_h;
            int max_comp_scroll = zc_comp_get_max_scroll();
            int new_scroll = s_drag_comp_start_scroll + (int)(scroll_ratio * max_comp_scroll);
            if (new_scroll < 0) new_scroll = 0;
            if (new_scroll > max_comp_scroll) new_scroll = max_comp_scroll;
            g_ui_state.comp_scroll_y = new_scroll;
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        }
    }

    /* Hover detection for components list */
    int prev_hov = g_ui_state.comp_hovered_idx;
    int new_hov = -1;
    if (pt_in_rc(&s_rc_comp_box, x, y)) {
        for (int i = 0; i < ZC_COMP_COUNT; ++i) {
            if (pt_in_rc(&s_rc_comp_items[i], x, y)) {
                new_hov = i;
                break;
            }
        }
    }
    if (new_hov != prev_hov) {
        g_ui_state.comp_hovered_idx = new_hov;
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    }
}

void zc_ui_handle_mouse_wheel(int delta, bool is_shift_down, bool is_ctrl_down) {
    DWORD now = GetTickCount();
    if (now - g_ui_state.last_wheel_time < 160) {
        g_ui_state.wheel_streak++;
    } else {
        g_ui_state.wheel_streak = 0;
    }
    g_ui_state.last_wheel_time = now;

    // 10x scrolling speed when Shift/Ctrl is held or when rapid continuous wheel ticks occur
    bool is_fast = is_shift_down || is_ctrl_down || (g_ui_state.wheel_streak > 2);
    int step = is_fast ? 200 : 20;

    // 0. Mouse wheel over Patch Components Box: scroll checklist
    if (pt_in_rc(&s_rc_comp_box, g_ui_state.mouse_x, g_ui_state.mouse_y)) {
        int max_comp_scroll = zc_comp_get_max_scroll();
        int step_y = (delta / WHEEL_DELTA) * 35;
        g_ui_state.comp_scroll_y -= step_y;
        if (g_ui_state.comp_scroll_y < 0) g_ui_state.comp_scroll_y = 0;
        if (g_ui_state.comp_scroll_y > max_comp_scroll) g_ui_state.comp_scroll_y = max_comp_scroll;
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    // In Full-Game mode, resolution and ball spheres are strictly locked
    if (g_ui_state.full_game_mode) {
        if (pt_in_rc(&s_rc_input_w, g_ui_state.mouse_x, g_ui_state.mouse_y) ||
            pt_in_rc(&s_rc_input_h, g_ui_state.mouse_x, g_ui_state.mouse_y) ||
            pt_in_rc(&s_rc_combo_res, g_ui_state.mouse_x, g_ui_state.mouse_y) ||
            pt_in_rc(&s_rc_combo_spheres, g_ui_state.mouse_x, g_ui_state.mouse_y)) {
            return;
        }
    }

    // 1. Mouse wheel over Width Input: fast scroll with Shift/Ctrl (min 480, no upper ceiling)
    if (pt_in_rc(&s_rc_input_w, g_ui_state.mouse_x, g_ui_state.mouse_y)) {
        int w_step = is_fast ? 100 : 10;
        if (delta > 0) g_ui_state.custom_w += w_step;
        else g_ui_state.custom_w -= w_step;
        if (g_ui_state.custom_w < 480) g_ui_state.custom_w = 480;
        zc_sync_res_preset_auto();
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    // 2. Mouse wheel over Height Input: fast scroll with Shift/Ctrl (min 320, no upper ceiling)
    if (pt_in_rc(&s_rc_input_h, g_ui_state.mouse_x, g_ui_state.mouse_y)) {
        int h_step = is_fast ? 100 : 10;
        if (delta > 0) g_ui_state.custom_h += h_step;
        else g_ui_state.custom_h -= h_step;
        if (g_ui_state.custom_h < 320) g_ui_state.custom_h = 320;
        zc_sync_res_preset_auto();
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    // 3. Mouse wheel over Resolution Combobox: cycle presets
    if (pt_in_rc(&s_rc_combo_res, g_ui_state.mouse_x, g_ui_state.mouse_y)) {
        if (delta > 0) {
            if (g_ui_state.res_preset > 0) g_ui_state.res_preset--;
        } else {
            if (g_ui_state.res_preset < 2) g_ui_state.res_preset++;
        }
        if (g_ui_state.res_preset == ZC_RES_PRESET_640x480) {
            g_ui_state.custom_w = 640; g_ui_state.custom_h = 480;
            for (int i = 54; i < 54 + 70; ++i) g_ui_state.comp_checked[i] = false;
        } else if (g_ui_state.res_preset == ZC_RES_PRESET_1200x675) {
            g_ui_state.custom_w = 1200; g_ui_state.custom_h = 675;
            if (!g_ui_state.is_lite) {
                for (int i = 54; i < 54 + 70; ++i) g_ui_state.comp_checked[i] = true;
            }
        }
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    // 4. Mouse wheel over Spheres Combobox: toggle spheres option
    if (!g_ui_state.is_lite && pt_in_rc(&s_rc_combo_spheres, g_ui_state.mouse_x, g_ui_state.mouse_y)) {
        g_ui_state.official_spheres = !g_ui_state.official_spheres;
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    // 5. Otherwise: Scroll live diagnostics console
    int lines = delta / WHEEL_DELTA * (is_fast ? 8 : 3);
    g_ui_state.log_scroll -= lines;
    int vis = g_ui_state.log_vis_lines > 0 ? g_ui_state.log_vis_lines : 14;
    int max_scroll = g_ui_state.log_count - vis;
    if (max_scroll < 0) max_scroll = 0;
    if (g_ui_state.log_scroll < 0) g_ui_state.log_scroll = 0;
    if (g_ui_state.log_scroll > max_scroll) g_ui_state.log_scroll = max_scroll;
    if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
}

void zc_ui_handle_char(char ch) {
    if (!g_ui_state.editing_custom_w && !g_ui_state.editing_custom_h) return;

    if (ch >= '0' && ch <= '9') {
        if (g_ui_state.edit_cursor_pos == 0) {
            // Initial selection: replace with new digit
            g_ui_state.edit_buf[0] = ch;
            g_ui_state.edit_buf[1] = '\0';
            g_ui_state.edit_cursor_pos = 1;
        } else {
            int len = (int)strlen(g_ui_state.edit_buf);
            if (len < 6) {
                g_ui_state.edit_buf[len] = ch;
                g_ui_state.edit_buf[len + 1] = '\0';
                g_ui_state.edit_cursor_pos = len + 1;
            }
        }
        int val = atoi(g_ui_state.edit_buf);
        if (g_ui_state.editing_custom_w) {
            if (val >= 480) {
                g_ui_state.custom_w = val;
                zc_sync_res_preset_auto();
            } else {
                g_ui_state.res_preset = ZC_RES_PRESET_CUSTOM;
            }
        } else if (g_ui_state.editing_custom_h) {
            if (val >= 320) {
                g_ui_state.custom_h = val;
                zc_sync_res_preset_auto();
            } else {
                g_ui_state.res_preset = ZC_RES_PRESET_CUSTOM;
            }
        }
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    } else if (ch == '\b') {
        if (g_ui_state.edit_cursor_pos == 0) {
            g_ui_state.edit_buf[0] = '\0';
            g_ui_state.edit_cursor_pos = 1;
        } else {
            int len = (int)strlen(g_ui_state.edit_buf);
            if (len > 0) {
                g_ui_state.edit_buf[len - 1] = '\0';
                g_ui_state.edit_cursor_pos = len - 1;
            }
        }
        int val = atoi(g_ui_state.edit_buf);
        if (g_ui_state.editing_custom_w) {
            if (val >= 480) {
                g_ui_state.custom_w = val;
                zc_sync_res_preset_auto();
            } else {
                g_ui_state.res_preset = ZC_RES_PRESET_CUSTOM;
            }
        } else if (g_ui_state.editing_custom_h) {
            if (val >= 320) {
                g_ui_state.custom_h = val;
                zc_sync_res_preset_auto();
            } else {
                g_ui_state.res_preset = ZC_RES_PRESET_CUSTOM;
            }
        }
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    } else if (ch == '\r' || ch == '\n') {
        zc_commit_custom_res_edit();
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    }
}

void zc_ui_handle_keydown(int vk) {
    if (vk == VK_ESCAPE) {
        g_ui_state.editing_custom_w = false;
        g_ui_state.editing_custom_h = false;
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    } else if (vk == VK_TAB) {
        if (g_ui_state.editing_custom_w) {
            zc_commit_custom_res_edit();
            g_ui_state.editing_custom_h = true;
            snprintf(g_ui_state.edit_buf, sizeof(g_ui_state.edit_buf), "%d", g_ui_state.custom_h);
            g_ui_state.edit_cursor_pos = (int)strlen(g_ui_state.edit_buf);
        } else if (g_ui_state.editing_custom_h) {
            zc_commit_custom_res_edit();
            g_ui_state.editing_custom_w = true;
            snprintf(g_ui_state.edit_buf, sizeof(g_ui_state.edit_buf), "%d", g_ui_state.custom_w);
            g_ui_state.edit_cursor_pos = (int)strlen(g_ui_state.edit_buf);
        }
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    }
}

void zc_ui_log(const char *msg) {
    if (!msg || !*msg) return;

    if (g_ui_state.log_count < 128) {
        strncpy(g_ui_state.log_lines[g_ui_state.log_count], msg, 159);
        g_ui_state.log_lines[g_ui_state.log_count][159] = '\0';
        g_ui_state.log_count++;
    } else {
        for (int i = 0; i < 127; ++i) {
            memcpy(g_ui_state.log_lines[i], g_ui_state.log_lines[i + 1], 160);
        }
        strncpy(g_ui_state.log_lines[127], msg, 159);
        g_ui_state.log_lines[127][159] = '\0';
    }

    // Auto scroll to bottom
    int vis = g_ui_state.log_vis_lines > 0 ? g_ui_state.log_vis_lines : 14;
    int max_scroll = g_ui_state.log_count - vis;
    if (max_scroll < 0) max_scroll = 0;
    g_ui_state.log_scroll = max_scroll;

    strncpy(g_ui_state.status_text, msg, sizeof(g_ui_state.status_text) - 1);

    if (g_ui_state.hwnd) {
        InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    }
}

/* Thread hook to ensure IFileOpenDialog window and explorer controls match current dark/light theme */
static HHOOK s_hCbtDialogHook = NULL;
static LRESULT CALLBACK CbtDialogHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HCBT_CREATEWND || nCode == HCBT_ACTIVATE) {
        HWND hwnd = (HWND)wParam;
        if (hwnd && IsWindow(hwnd)) {
            update_window_theme_attributes(hwnd, g_ui_state.theme == ZC_THEME_DARK);
        }
    }
    return CallNextHookEx(s_hCbtDialogHook, nCode, wParam, lParam);
}

void zc_ui_browse_folder(void) {
    bool is_dark = (g_ui_state.theme == ZC_THEME_DARK);

    /* 1. Ensure window attributes & preferred app mode match current theme prior to dialog creation */
    update_window_theme_attributes(g_ui_state.hwnd, is_dark);

    HRESULT hr_co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    static const GUID s_CLSID_FileOpenDialog = { 0xdc1c5a9c, 0xe88a, 0x4dde, { 0xa5, 0xa1, 0x60, 0xf8, 0x2a, 0x20, 0xae, 0xf7 } };
    static const GUID s_IID_IFileOpenDialog  = { 0xd57c7288, 0xd4ad, 0x4768, { 0xbe, 0x02, 0x9d, 0x96, 0x95, 0x32, 0xd9, 0x60 } };
    static const GUID s_IID_IShellItem       = { 0x43826d1e, 0xe718, 0x42ee, { 0xbc, 0x55, 0xa1, 0xe2, 0x61, 0xc3, 0x7b, 0xfe } };

    IFileOpenDialog *pfd = NULL;
    HRESULT hr = CoCreateInstance(&s_CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &s_IID_IFileOpenDialog, (void **)&pfd);
    bool picked = false;

    if (SUCCEEDED(hr) && pfd) {
        DWORD dwFlags = 0;
        pfd->lpVtbl->GetOptions(pfd, &dwFlags);
        pfd->lpVtbl->SetOptions(pfd, dwFlags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        pfd->lpVtbl->SetTitle(pfd, L"Select Zuma Deluxe Installation Directory");
        pfd->lpVtbl->SetOkButtonLabel(pfd, L"Select Folder");

        /* Set initial directory if already set */
        if (g_ui_state.zuma_dir[0] != '\0') {
            typedef HRESULT (WINAPI *PFN_SHCreateItemFromParsingName)(PCWSTR, void*, const GUID*, void**);
            HMODULE hShell = GetModuleHandleA("shell32.dll");
            if (hShell) {
                PFN_SHCreateItemFromParsingName pfnSHCreate = (PFN_SHCreateItemFromParsingName)GetProcAddress(hShell, "SHCreateItemFromParsingName");
                if (pfnSHCreate) {
                    wchar_t winit[MAX_PATH];
                    MultiByteToWideChar(CP_ACP, 0, g_ui_state.zuma_dir, -1, winit, MAX_PATH);
                    IShellItem *psi_folder = NULL;
                    if (SUCCEEDED(pfnSHCreate(winit, NULL, &s_IID_IShellItem, (void **)&psi_folder)) && psi_folder) {
                        pfd->lpVtbl->SetFolder(pfd, psi_folder);
                        psi_folder->lpVtbl->Release(psi_folder);
                    }
                }
            }
        }

        /* Hook to enforce dark/light theme on modern explorer dialog */
        s_hCbtDialogHook = SetWindowsHookExA(WH_CBT, CbtDialogHookProc, NULL, GetCurrentThreadId());

        hr = pfd->lpVtbl->Show(pfd, g_ui_state.hwnd);

        if (s_hCbtDialogHook) {
            UnhookWindowsHookEx(s_hCbtDialogHook);
            s_hCbtDialogHook = NULL;
        }

        if (SUCCEEDED(hr)) {
            IShellItem *psi = NULL;
            hr = pfd->lpVtbl->GetResult(pfd, &psi);
            if (SUCCEEDED(hr) && psi) {
                PWSTR pszPath = NULL;
                hr = psi->lpVtbl->GetDisplayName(psi, SIGDN_FILESYSPATH, &pszPath);
                if (SUCCEEDED(hr) && pszPath) {
                    char path[MAX_PATH];
                    WideCharToMultiByte(CP_ACP, 0, pszPath, -1, path, sizeof(path), NULL, NULL);
                    CoTaskMemFree(pszPath);
                    strncpy(g_ui_state.zuma_dir, path, sizeof(g_ui_state.zuma_dir) - 1);
                    refresh_zuma_status();
                    save_zc_config(g_ui_state.is_lite);
                    char msg[256];
                    snprintf(msg, sizeof(msg), "Selected game folder: %s", g_ui_state.zuma_dir);
                    zc_ui_log(msg);
                    picked = true;
                }
                psi->lpVtbl->Release(psi);
            }
        }
        pfd->lpVtbl->Release(pfd);
    }

    if (!picked && hr != (HRESULT)0x800704C7 && hr != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        /* Fallback to legacy SHBrowseForFolderA if IFileOpenDialog fails or cannot be shown */
        BROWSEINFOA bi;
        memset(&bi, 0, sizeof(bi));
        bi.hwndOwner = g_ui_state.hwnd;
        bi.lpszTitle = "Select Zuma Deluxe Installation Directory:";
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

        PIDLIST_ABSOLUTE pidl = SHBrowseForFolderA(&bi);
        if (pidl) {
            char path[MAX_PATH];
            if (SHGetPathFromIDListA(pidl, path)) {
                strncpy(g_ui_state.zuma_dir, path, sizeof(g_ui_state.zuma_dir) - 1);
                refresh_zuma_status();
                save_zc_config(g_ui_state.is_lite);
                char msg[256];
                snprintf(msg, sizeof(msg), "Selected game folder: %s", g_ui_state.zuma_dir);
                zc_ui_log(msg);
                picked = true;
            }
            CoTaskMemFree(pidl);
        }
    }

    if (SUCCEEDED(hr_co)) {
        CoUninitialize();
    }
}

/* Worker Threads */
static DWORD WINAPI PatchWorkerThread(LPVOID lpParam) {
    (void)lpParam;
    g_ui_state.is_patching = true;
    g_ui_state.patch_progress = 0.1f;

    int w = 640, h = 480;
    if (g_ui_state.res_preset == ZC_RES_PRESET_1200x675) {
        w = 1200; h = 675;
    } else if (g_ui_state.res_preset == ZC_RES_PRESET_CUSTOM) {
        w = g_ui_state.custom_w; h = g_ui_state.custom_h;
    }

    zc_patch_options_t opts;
    memset(&opts, 0, sizeof(opts));
    strncpy(opts.target_zuma_dir, g_ui_state.zuma_dir, sizeof(opts.target_zuma_dir) - 1);
    strncpy(opts.target_exe_name, g_ui_state.zuma_exe_name, sizeof(opts.target_exe_name) - 1);
    opts.width = w;
    opts.height = h;
    opts.is_lite = g_ui_state.is_lite;
    opts.official_spheres = g_ui_state.official_spheres;
    opts.full_game_mode = g_ui_state.full_game_mode;
    memcpy(opts.comp_checked, g_ui_state.comp_checked, sizeof(opts.comp_checked));
    opts.logger = zc_ui_log;

    zc_patch_result_t res;
    bool ok = zc_pe_patch_game(&opts, &res);

    g_ui_state.is_patching = false;
    g_ui_state.patch_success = ok;
    g_ui_state.patch_progress = ok ? 1.0f : 0.0f;

    refresh_zuma_status();
    if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    return ok ? 0 : 1;
}

static DWORD WINAPI RestoreWorkerThread(LPVOID lpParam) {
    (void)lpParam;
    g_ui_state.is_patching = true;
    bool ok = zc_restore_vanilla(g_ui_state.zuma_dir, zc_ui_log);
    g_ui_state.is_patching = false;
    g_ui_state.patch_success = false;
    refresh_zuma_status();
    if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
    return ok ? 0 : 1;
}

void zc_ui_trigger_patch(void) {
    if (g_ui_state.is_patching) return;
    if (!g_ui_state.is_valid_dir) {
        zc_ui_log("[ERROR] Cannot patch: Invalid Zuma Deluxe directory.");
        return;
    }

    if (!g_ui_state.full_game_mode) {
        bool has_unchecked_blue = false;
        bool has_orphan_dependent = false;
        char orphan_reason[512] = {0};

        for (int i = 0; i < ZC_COMP_COUNT; ++i) {
            if (zc_ui_is_comp_omitted(i)) continue;
            if (g_comp_metas[i].type == ZC_COMP_TYPE_CORE) {
                if (!g_ui_state.comp_checked[i]) {
                    has_unchecked_blue = true;
                }
            } else if (g_comp_metas[i].type == ZC_COMP_TYPE_DEPENDENT_CRITICAL) {
                int p = g_comp_metas[i].parent_dep;
                if (p >= 0 && p < ZC_COMP_COUNT && g_ui_state.comp_checked[p] && !g_ui_state.comp_checked[i]) {
                    has_orphan_dependent = true;
                    if (!orphan_reason[0]) {
                        snprintf(orphan_reason, sizeof(orphan_reason),
                                 "'%s' is unchecked while parent '%s' is enabled",
                                 g_comp_metas[i].name, g_comp_metas[p].name);
                    }
                }
            }
        }

        if (has_unchecked_blue || has_orphan_dependent) {
            char warn_msg[1024];
            if (has_unchecked_blue && has_orphan_dependent) {
                snprintf(warn_msg, sizeof(warn_msg),
                         "Core module zumadllchecker.dll is unchecked, AND required child asset(s) are missing while their parent DLL is enabled (%s).\n\nRunning Zuma.exe without these components will cause startup or runtime crashes. Do you want to proceed anyway?",
                         orphan_reason);
            } else if (has_unchecked_blue) {
                snprintf(warn_msg, sizeof(warn_msg),
                         "Core module zumadllchecker.dll is unchecked.\n\nRunning Zuma.exe without this essential guard will cause startup failures. Do you want to proceed anyway?");
            } else {
                snprintf(warn_msg, sizeof(warn_msg),
                         "Dependent component conflict detected: %s.\n\nRunning a sidecar module without its required assets or configuration files will cause runtime errors or crashes. Do you want to proceed anyway?",
                         orphan_reason);
            }

            if (g_ui_state.hwnd && IsWindow(g_ui_state.hwnd)) {
                if (!zc_show_themed_confirm_dialog(
                        g_ui_state.hwnd,
                        "Component Conflict Warning",
                        "Component Prerequisite Warning",
                        warn_msg)) {
                    zc_ui_log("[PATCH] Patch cancelled by user due to unchecked components or missing dependencies.");
                    return;
                }
            }
        }
    }

    CreateThread(NULL, 0, PatchWorkerThread, NULL, 0, NULL);
}

void zc_ui_trigger_restore(void) {
    if (g_ui_state.is_patching) return;
    if (!g_ui_state.is_valid_dir) {
        zc_ui_log("[ERROR] Cannot restore: Invalid Zuma Deluxe directory.");
        return;
    }
    if (g_ui_state.hwnd && IsWindow(g_ui_state.hwnd)) {
        if (!zc_show_themed_confirm_dialog(g_ui_state.hwnd, "Restore Original Files",
                                          "Restore Original Zuma Deluxe?",
                                          "This will remove all patch files and restore your original Zuma Deluxe executable and game files. Continue?")) {
            return;
        }
    }
    CreateThread(NULL, 0, RestoreWorkerThread, NULL, 0, NULL);
}

void zc_ui_trigger_launch(void) {
    if (!g_ui_state.is_valid_dir) return;
    char exe_path[MAX_PATH];
    snprintf(exe_path, sizeof(exe_path), "%s\\%s", g_ui_state.zuma_dir, g_ui_state.zuma_exe_name);

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);

    zc_ui_log("[LAUNCH] Launching game executable: Zuma.exe");
    if (CreateProcessA(exe_path, NULL, NULL, NULL, FALSE, 0, NULL, g_ui_state.zuma_dir, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        zc_ui_log("[SUCCESS] Zuma Deluxe launched successfully!");
    } else {
        zc_ui_log("[ERROR] Failed to launch game executable.");
    }
}

/* User Input & Click Dispatcher */
void zc_ui_handle_click(int x, int y) {
    // 1. If Resolution Dropdown is open
    if (g_ui_state.open_dropdown == ZC_DROPDOWN_RES) {
        if (pt_in_rc(&s_rc_menu_res_items[0], x, y)) {
            g_ui_state.res_preset = ZC_RES_PRESET_640x480;
            g_ui_state.custom_w = 640;
            g_ui_state.custom_h = 480;
            for (int i = 54; i < 54 + 70; ++i) {
                g_ui_state.comp_checked[i] = false;
            }
            g_ui_state.editing_custom_w = false;
            g_ui_state.editing_custom_h = false;
            g_ui_state.open_dropdown = ZC_DROPDOWN_NONE;
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
            return;
        }
        if (pt_in_rc(&s_rc_menu_res_items[1], x, y)) {
            bool was_640 = (g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480);
            g_ui_state.res_preset = ZC_RES_PRESET_1200x675;
            g_ui_state.custom_w = 1200;
            g_ui_state.custom_h = 675;
            if (was_640 && !g_ui_state.is_lite) {
                for (int i = 54; i < 54 + 70; ++i) {
                    g_ui_state.comp_checked[i] = true;
                }
            }
            g_ui_state.editing_custom_w = false;
            g_ui_state.editing_custom_h = false;
            g_ui_state.open_dropdown = ZC_DROPDOWN_NONE;
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
            return;
        }
        if (pt_in_rc(&s_rc_menu_res_items[2], x, y)) {
            g_ui_state.res_preset = ZC_RES_PRESET_CUSTOM;
            g_ui_state.editing_custom_w = true;
            g_ui_state.editing_custom_h = false;
            snprintf(g_ui_state.edit_buf, sizeof(g_ui_state.edit_buf), "%d", g_ui_state.custom_w);
            g_ui_state.edit_cursor_pos = (int)strlen(g_ui_state.edit_buf);
            g_ui_state.open_dropdown = ZC_DROPDOWN_NONE;
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
            return;
        }
        g_ui_state.open_dropdown = ZC_DROPDOWN_NONE;
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    // 2. If Spheres Dropdown is open
    if (g_ui_state.open_dropdown == ZC_DROPDOWN_SPHERES) {
        if (!g_ui_state.is_lite) {
            if (pt_in_rc(&s_rc_menu_sph_items[0], x, y)) {
                g_ui_state.official_spheres = true;
                g_ui_state.open_dropdown = ZC_DROPDOWN_NONE;
                if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
                return;
            }
            if (pt_in_rc(&s_rc_menu_sph_items[1], x, y)) {
                g_ui_state.official_spheres = false;
                g_ui_state.open_dropdown = ZC_DROPDOWN_NONE;
                if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
                return;
            }
        }
        g_ui_state.open_dropdown = ZC_DROPDOWN_NONE;
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    // Sub-Toolbar Segment Switch (Patch-Only vs Full-Game)
    if (pt_in_rc(&s_rc_seg_patch_only, x, y)) {
        if (g_ui_state.full_game_mode) {
            g_ui_state.full_game_mode = false;
            g_ui_state.res_preset = ZC_RES_PRESET_640x480;
            g_ui_state.custom_w = 640;
            g_ui_state.custom_h = 480;
            save_zc_config(g_ui_state.is_lite);
            zc_ui_log("[MODE] Switched to Patch-Only Mode (Fully customizable components).");
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        }
        return;
    }

    if (pt_in_rc(&s_rc_seg_full_game, x, y)) {
        if (!g_ui_state.full_game_mode) {
            g_ui_state.full_game_mode = true;
            g_ui_state.res_preset = g_ui_state.is_lite ? ZC_RES_PRESET_640x480 : ZC_RES_PRESET_1200x675;
            g_ui_state.custom_w = g_ui_state.is_lite ? 640 : 1200;
            g_ui_state.custom_h = g_ui_state.is_lite ? 480 : 675;
            g_ui_state.official_spheres = true;
            for (int i = 0; i < ZC_COMP_COUNT; ++i) {
                if (zc_ui_is_comp_omitted(i)) {
                    g_ui_state.comp_checked[i] = false;
                } else {
                    g_ui_state.comp_checked[i] = true;
                }
            }
            save_zc_config(g_ui_state.is_lite);
            zc_ui_log("[MODE] Switched to Full-Game Mode (Standard complete package).");
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        }
        return;
    }

    // Dismiss active text editing on outside click unless clicking inputs
    if (!pt_in_rc(&s_rc_input_w, x, y) && !pt_in_rc(&s_rc_input_h, x, y)) {
        zc_commit_custom_res_edit();
    }

    // In Full-Game mode, resolution and ball spheres are strictly locked
    if (g_ui_state.full_game_mode) {
        if (pt_in_rc(&s_rc_input_w, x, y) || pt_in_rc(&s_rc_input_h, x, y) ||
            pt_in_rc(&s_rc_combo_res, x, y) || pt_in_rc(&s_rc_combo_spheres, x, y)) {
            return;
        }
    }

    // 3. Normal Controls Click (Patch-Only mode customizable controls)
    if (pt_in_rc(&s_rc_input_w, x, y)) {
        if (g_ui_state.editing_custom_h) {
            zc_commit_custom_res_edit();
        }
        g_ui_state.editing_custom_w = true;
        g_ui_state.editing_custom_h = false;
        snprintf(g_ui_state.edit_buf, sizeof(g_ui_state.edit_buf), "%d", g_ui_state.custom_w);
        g_ui_state.edit_cursor_pos = (int)strlen(g_ui_state.edit_buf);
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    if (pt_in_rc(&s_rc_input_h, x, y)) {
        if (g_ui_state.editing_custom_w) {
            zc_commit_custom_res_edit();
        }
        g_ui_state.editing_custom_h = true;
        g_ui_state.editing_custom_w = false;
        snprintf(g_ui_state.edit_buf, sizeof(g_ui_state.edit_buf), "%d", g_ui_state.custom_h);
        g_ui_state.edit_cursor_pos = (int)strlen(g_ui_state.edit_buf);
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    if (pt_in_rc(&s_rc_combo_res, x, y)) {
        g_ui_state.open_dropdown = (g_ui_state.open_dropdown == ZC_DROPDOWN_RES) ? ZC_DROPDOWN_NONE : ZC_DROPDOWN_RES;
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    if (pt_in_rc(&s_rc_combo_spheres, x, y)) {
        if (!g_ui_state.is_lite) {
            g_ui_state.open_dropdown = (g_ui_state.open_dropdown == ZC_DROPDOWN_SPHERES) ? ZC_DROPDOWN_NONE : ZC_DROPDOWN_SPHERES;
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        }
        return;
    }

    // Patch Components Check All / Deselect All
    if (!g_ui_state.full_game_mode) {
        if (pt_in_rc(&s_rc_btn_comp_check_all, x, y)) {
            for (int i = 0; i < ZC_COMP_COUNT; ++i) {
                if (zc_ui_is_comp_omitted(i)) continue;
                g_ui_state.comp_checked[i] = true;
            }
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
            return;
        }

        if (pt_in_rc(&s_rc_btn_comp_desel_all, x, y)) {
            for (int i = 0; i < ZC_COMP_COUNT; ++i) {
                g_ui_state.comp_checked[i] = false;
            }
            if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
            return;
        }

        // Category and Item clicks inside comp_box
        if (pt_in_rc(&s_rc_comp_box, x, y)) {
            // Category All / None buttons
            for (int c = 0; c < ZC_COMP_CAT_COUNT; ++c) {
                bool is_cat3_omitted = (c == 3 && g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480);
                if (pt_in_rc(&s_rc_comp_cat_all[c], x, y)) {
                    if (is_cat3_omitted) return;
                    for (int i = s_comp_cats[c].start_idx; i < s_comp_cats[c].start_idx + s_comp_cats[c].count; ++i) {
                        if (zc_ui_is_comp_omitted(i)) continue;
                        g_ui_state.comp_checked[i] = true;
                    }
                    if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
                    return;
                }
                if (pt_in_rc(&s_rc_comp_cat_none[c], x, y)) {
                    if (is_cat3_omitted) return;
                    for (int i = s_comp_cats[c].start_idx; i < s_comp_cats[c].start_idx + s_comp_cats[c].count; ++i) {
                        g_ui_state.comp_checked[i] = false;
                    }
                    if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
                    return;
                }
            }

            // Item toggle click
            for (int i = 0; i < ZC_COMP_COUNT; ++i) {
                if (pt_in_rc(&s_rc_comp_items[i], x, y)) {
                    if (zc_ui_is_comp_omitted(i)) {
                        return; // Omitted cannot be changed
                    }
                    g_ui_state.comp_checked[i] = !g_ui_state.comp_checked[i];
                    if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
                    return;
                }
            }
        }
    }

    if (pt_in_rc(&s_rc_comp_scroll_thumb, x, y)) {
        s_is_dragging_comp_scroll = true;
        s_drag_comp_start_y = y;
        s_drag_comp_start_scroll = g_ui_state.comp_scroll_y;
        SetCapture(g_ui_state.hwnd);
        return;
    }

    if (pt_in_rc(&s_rc_comp_scroll_track, x, y)) {
        int max_comp_scroll = zc_comp_get_max_scroll();
        if (y < s_rc_comp_scroll_thumb.top) {
            g_ui_state.comp_scroll_y -= 80;
        } else if (y > s_rc_comp_scroll_thumb.bottom) {
            g_ui_state.comp_scroll_y += 80;
        }
        if (g_ui_state.comp_scroll_y < 0) g_ui_state.comp_scroll_y = 0;
        if (g_ui_state.comp_scroll_y > max_comp_scroll) g_ui_state.comp_scroll_y = max_comp_scroll;
        if (g_ui_state.hwnd) InvalidateRect(g_ui_state.hwnd, NULL, FALSE);
        return;
    }

    if (pt_in_rc(&s_rc_btn_browse, x, y)) {
        zc_ui_browse_folder();
        return;
    }

    if (pt_in_rc(&s_rc_btn_patch, x, y)) {
        zc_ui_trigger_patch();
        return;
    }

    if (pt_in_rc(&s_rc_btn_restore, x, y)) {
        zc_ui_trigger_restore();
        return;
    }

    if (pt_in_rc(&s_rc_btn_launch, x, y)) {
        zc_ui_trigger_launch();
        return;
    }

    if (pt_in_rc(&s_rc_scroll_thumb, x, y)) {
        g_ui_state.is_dragging_scroll = true;
        g_ui_state.drag_start_y = y;
        g_ui_state.drag_start_scroll = g_ui_state.log_scroll;
        SetCapture(g_ui_state.hwnd);
        return;
    }
}

/* Helper Drawing Functions (Directly matching ZuPather's GDI engine) */
static void draw_zupather_card(HDC hdc, int x, int y, int w, int h, const char *title, const zc_theme_colors_t *th, bool is_dark) {
    HBRUSH br = CreateSolidBrush(th->card_bg);
    HPEN pen = CreatePen(PS_SOLID, 1, th->card_border);
    HPEN old_pen = (HPEN)SelectObject(hdc, pen);
    HBRUSH old_br = (HBRUSH)SelectObject(hdc, br);
    RoundRect(hdc, x, y, x + w, y + h, 6, 6);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(br);
    DeleteObject(pen);

    if (title && title[0]) {
        RECT rc_t = { x + 12, y + 8, x + w - 12, y + 26 };
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, th->text_accent_blue);
        HFONT old_f = (HFONT)SelectObject(hdc, g_ui_state.font_primary_bold);
        DrawTextA(hdc, title, -1, &rc_t, DT_SINGLELINE | DT_LEFT | DT_TOP | DT_NOPREFIX);
        SelectObject(hdc, old_f);
    }
}

static void draw_zupather_button(HDC hdc, const RECT *rc, const char *label, bool is_primary, bool is_pressed, bool is_hover, bool is_disabled, const zc_theme_colors_t *th, HFONT font) {
    COLORREF bg_col;
    COLORREF border_col;
    COLORREF text_col;

    if (is_disabled) {
        bg_col = th->card_bg;
        border_col = th->card_border;
        text_col = th->text_dim;
    } else if (is_primary) {
        if (g_ui_state.theme == ZC_THEME_DARK) {
            bg_col = is_pressed ? RGB(72, 145, 210) : (is_hover ? RGB(120, 190, 250) : th->text_accent_blue);
            border_col = th->text_accent_blue;
            text_col = RGB(12, 15, 20); /* High-contrast black on bright pastel cyan in Dark Mode */
        } else {
            bg_col = is_pressed ? RGB(18, 70, 140) : (is_hover ? RGB(40, 110, 200) : th->text_accent_blue);
            border_col = th->text_accent_blue;
            text_col = RGB(255, 255, 255); /* High-contrast white on dark navy in Light Mode */
        }
    } else {
        bg_col = is_pressed ? th->btn_bg_pressed : (is_hover ? (g_ui_state.theme == ZC_THEME_DARK ? RGB(45, 52, 64) : RGB(235, 240, 248)) : th->btn_bg);
        border_col = is_hover ? th->text_accent_blue : th->btn_border;
        text_col = th->btn_text;
    }

    HBRUSH br = CreateSolidBrush(bg_col);
    HPEN pen = CreatePen(PS_SOLID, 1, border_col);
    HBRUSH old_br = (HBRUSH)SelectObject(hdc, br);
    HPEN old_pen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, 4, 4);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(br);
    DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, text_col);
    HFONT old_f = (HFONT)SelectObject(hdc, font ? font : g_ui_state.font_primary_regular);
    DrawTextA(hdc, label, -1, (RECT*)rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
    SelectObject(hdc, old_f);
}

/* ZuPather Clean 1px Number Input Box with Non-Destructive Caret */
static void draw_zupather_num_input(HDC hdc, RECT rc, int val, bool is_editing, const char *edit_buf, bool is_dark, const zc_theme_colors_t *th, bool is_locked) {
    COLORREF bg = is_locked ? (is_dark ? RGB(26, 30, 38) : RGB(232, 236, 242))
                            : (is_editing ? (is_dark ? RGB(14, 18, 24) : RGB(242, 247, 255))
                                          : (is_dark ? RGB(20, 23, 28) : RGB(255, 255, 255)));
    COLORREF border = is_locked ? (is_dark ? RGB(55, 62, 75) : RGB(175, 182, 192))
                                : (is_editing ? th->text_accent_blue : th->card_border);

    HBRUSH br = CreateSolidBrush(bg);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HBRUSH old_br = (HBRUSH)SelectObject(hdc, br);
    HPEN old_pen = (HPEN)SelectObject(hdc, pen);
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(br);
    DeleteObject(pen);

    char txt[32];
    if (is_editing && !is_locked) {
        snprintf(txt, sizeof(txt), "%s", edit_buf);
    } else {
        snprintf(txt, sizeof(txt), "%d", val);
    }

    SetBkMode(hdc, TRANSPARENT);
    COLORREF text_col = is_locked ? th->text_dim : (is_editing ? th->text_accent_blue : th->text_primary);
    SetTextColor(hdc, text_col);
    SelectObject(hdc, g_ui_state.font_mono_regular);
    DrawTextA(hdc, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    if (is_editing && !is_locked) {
        SIZE sz;
        GetTextExtentPoint32A(hdc, txt, (int)strlen(txt), &sz);
        int cx = (rc.left + rc.right) / 2 + sz.cx / 2 + 2;
        if (cx > rc.right - 4) cx = rc.right - 4;
        int cy1 = rc.top + 4;
        int cy2 = rc.bottom - 4;
        HPEN caret_pen = CreatePen(PS_SOLID, 1, th->text_accent_blue);
        HPEN old_cp = (HPEN)SelectObject(hdc, caret_pen);
        MoveToEx(hdc, cx, cy1, NULL);
        LineTo(hdc, cx, cy2);
        SelectObject(hdc, old_cp);
        DeleteObject(caret_pen);
    }
}

static void draw_zupather_pill(HDC hdc, const RECT *rc, const char *label, bool is_active, bool is_hover, const zc_theme_colors_t *th, HFONT font) {
    COLORREF bg_col;
    COLORREF bd_col;
    COLORREF txt_col;

    if (is_active) {
        bg_col = th->text_accent_blue;
        bd_col = th->text_accent_blue;
        txt_col = RGB(255, 255, 255);
    } else {
        bg_col = is_hover ? (g_ui_state.theme == ZC_THEME_DARK ? RGB(42, 48, 60) : RGB(230, 235, 245)) : th->btn_bg;
        bd_col = is_hover ? th->text_accent_blue : th->btn_border;
        txt_col = th->text_primary;
    }

    HBRUSH br = CreateSolidBrush(bg_col);
    HPEN pen = CreatePen(PS_SOLID, 1, bd_col);
    HBRUSH old_br = (HBRUSH)SelectObject(hdc, br);
    HPEN old_pen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, 4, 4);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(br);
    DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, txt_col);
    HFONT old_f = (HFONT)SelectObject(hdc, is_active ? g_ui_state.font_primary_bold : (font ? font : g_ui_state.font_primary_regular));
    DrawTextA(hdc, label, -1, (RECT*)rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
    SelectObject(hdc, old_f);
}

/* ZuPather Segmented Switch Tab Drawing (Matches Curve Tools tab style exactly) */
static void draw_zupather_segment(HDC hdc, const RECT *rc, const char *label, bool is_active, bool is_hover, const zc_theme_colors_t *th, bool is_dark, HFONT font) {
    if (is_active) {
        HBRUSH br = CreateSolidBrush(th->text_accent_blue);
        FillRect(hdc, rc, br);
        DeleteObject(br);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, is_dark ? RGB(18, 20, 24) : RGB(255, 255, 255));
        HFONT old_f = (HFONT)SelectObject(hdc, g_ui_state.font_primary_bold);
        DrawTextA(hdc, label, -1, (RECT *)rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        SelectObject(hdc, old_f);
    } else {
        COLORREF bg = is_hover ? (is_dark ? RGB(45, 52, 65) : RGB(222, 228, 238)) : (is_dark ? RGB(36, 40, 48) : RGB(236, 240, 246));
        HBRUSH br = CreateSolidBrush(bg);
        FillRect(hdc, rc, br);
        DeleteObject(br);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, is_hover ? th->text_primary : th->text_secondary);
        HFONT old_f = (HFONT)SelectObject(hdc, font ? font : g_ui_state.font_primary_regular);
        DrawTextA(hdc, label, -1, (RECT *)rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        SelectObject(hdc, old_f);
    }
}

/* ZuPather Themed Combobox Drawing (Bit-for-bit parity with ZuPather Settings modal) */
static void draw_zupather_combobox(HDC hdc, RECT rc, const char *text, bool is_dark, bool is_open, bool is_hovered, bool is_single_choice) {
    COLORREF bg_col = is_dark ? RGB(36, 40, 48) : RGB(255, 255, 255);
    COLORREF border_col = is_dark ? (is_open ? RGB(97, 175, 239) : ((is_hovered && !is_single_choice) ? RGB(90, 100, 118) : RGB(70, 78, 92)))
                                  : (is_open ? RGB(24, 90, 175) : ((is_hovered && !is_single_choice) ? RGB(140, 150, 165) : RGB(175, 182, 194)));
    COLORREF text_col;
    if (is_single_choice) {
        text_col = is_dark ? RGB(105, 112, 126) : RGB(150, 156, 168); /* 50% opacity dimmed text */
    } else {
        text_col = is_dark ? RGB(222, 226, 235) : RGB(32, 36, 44);
    }
    COLORREF arrow_col = is_dark ? RGB(160, 168, 182) : RGB(85, 92, 105);

    HBRUSH bg_br = CreateSolidBrush(bg_col);
    FillRect(hdc, &rc, bg_br);
    DeleteObject(bg_br);

    HPEN pen = CreatePen(PS_SOLID, 1, border_col);
    HPEN old_pen = (HPEN)SelectObject(hdc, pen);
    HBRUSH old_br = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);

    int btn_w = 18;
    if (!is_single_choice) {
        HPEN sep_pen = CreatePen(PS_SOLID, 1, border_col);
        old_pen = (HPEN)SelectObject(hdc, sep_pen);
        MoveToEx(hdc, rc.right - btn_w, rc.top + 3, NULL);
        LineTo(hdc, rc.right - btn_w, rc.bottom - 3);
        SelectObject(hdc, old_pen);
        DeleteObject(sep_pen);

        int arrow_cx = rc.right - btn_w / 2;
        int arrow_cy = (rc.top + rc.bottom) / 2;
        POINT pts[3];
        pts[0].x = arrow_cx - 4; pts[0].y = arrow_cy - 2;
        pts[1].x = arrow_cx + 4; pts[1].y = arrow_cy - 2;
        pts[2].x = arrow_cx;     pts[2].y = arrow_cy + 2;

        HBRUSH ar_br = CreateSolidBrush(arrow_col);
        HPEN ar_pen = CreatePen(PS_SOLID, 1, arrow_col);
        old_pen = (HPEN)SelectObject(hdc, ar_pen);
        old_br = (HBRUSH)SelectObject(hdc, ar_br);
        Polygon(hdc, pts, 3);
        SelectObject(hdc, old_br);
        SelectObject(hdc, old_pen);
        DeleteObject(ar_br);
        DeleteObject(ar_pen);
    }

    const char *render_text = text;
    if (is_single_choice && strncmp(render_text, "1. ", 3) == 0) {
        render_text += 3;
    }

    RECT rc_text = { rc.left + 8, rc.top, rc.right - (is_single_choice ? 8 : btn_w + 4), rc.bottom };
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, text_col);
    HFONT old_font = (HFONT)SelectObject(hdc, g_ui_state.font_primary_regular);
    DrawTextA(hdc, render_text, -1, &rc_text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    SelectObject(hdc, old_font);
}

/* ZuPather Themed Dropdown Popup List (Bit-for-bit parity with ZuPather Settings dropdown) */
static void draw_zupather_dropdown_popup(HDC hdc, RECT combo_rc, const char **items, int item_count, int sel_idx, int mouse_x, int mouse_y, bool is_dark, RECT *out_item_rects) {
    int item_h = 22;
    int total_h = item_count * item_h + 2;
    RECT pop_rc = { combo_rc.left, combo_rc.bottom + 1, combo_rc.right, combo_rc.bottom + 1 + total_h };

    COLORREF pop_bg = is_dark ? RGB(32, 36, 44) : RGB(255, 255, 255);
    COLORREF pop_border = is_dark ? RGB(70, 78, 92) : RGB(175, 182, 194);
    COLORREF sel_bg = is_dark ? RGB(45, 60, 85) : RGB(215, 230, 252);
    COLORREF text_col = is_dark ? RGB(225, 230, 240) : RGB(30, 35, 45);
    COLORREF sel_text = is_dark ? RGB(255, 255, 255) : RGB(10, 30, 60);

    HBRUSH bg_br = CreateSolidBrush(pop_bg);
    FillRect(hdc, &pop_rc, bg_br);
    DeleteObject(bg_br);

    HPEN pen = CreatePen(PS_SOLID, 1, pop_border);
    HPEN old_pen = (HPEN)SelectObject(hdc, pen);
    HBRUSH old_br = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, pop_rc.left, pop_rc.top, pop_rc.right, pop_rc.bottom);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);

    HFONT old_f = (HFONT)SelectObject(hdc, g_ui_state.font_primary_regular);
    for (int i = 0; i < item_count; ++i) {
        RECT item_rc = { pop_rc.left + 1, pop_rc.top + 1 + i * item_h, pop_rc.right - 1, pop_rc.top + 1 + (i + 1) * item_h };
        if (out_item_rects) {
            out_item_rects[i] = item_rc;
        }

        bool is_sel = (i == sel_idx);
        bool is_hov = pt_in_rc(&item_rc, mouse_x, mouse_y);

        if (is_sel || is_hov) {
            HBRUSH sel_br = CreateSolidBrush(sel_bg);
            FillRect(hdc, &item_rc, sel_br);
            DeleteObject(sel_br);
        }

        RECT text_rc = item_rc;
        text_rc.left += 8;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, (is_sel || is_hov) ? sel_text : text_col);
        DrawTextA(hdc, items[i], -1, &text_rc, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    }
    SelectObject(hdc, old_f);
}

/* Master GDI Rendering Engine */
void zc_ui_render(HDC hdc) {
    int w = g_ui_state.window_w;
    int h = g_ui_state.window_h;
    if (w <= 0 || h <= 0) return;

    HDC screen_dc = hdc ? hdc : GetDC(NULL);

    // Double-buffered GDI context
    if (!g_ui_state.mem_dc) {
        g_ui_state.mem_dc = CreateCompatibleDC(screen_dc);
    }
    if (!g_ui_state.mem_bmp || g_ui_state.mem_w != w || g_ui_state.mem_h != h) {
        if (g_ui_state.mem_bmp) DeleteObject(g_ui_state.mem_bmp);
        g_ui_state.mem_bmp = CreateCompatibleBitmap(screen_dc, w, h);
        g_ui_state.mem_w = w;
        g_ui_state.mem_h = h;
        SelectObject(g_ui_state.mem_dc, g_ui_state.mem_bmp);
    }

    if (!hdc && screen_dc) {
        ReleaseDC(NULL, screen_dc);
    }

    HDC mem = g_ui_state.mem_dc;
    const zc_theme_colors_t *th = get_theme();
    bool is_dark = (g_ui_state.theme == ZC_THEME_DARK);

    // 1. Fill Workspace Background
    RECT rc_bg = { 0, 0, w, h };
    HBRUSH br_ws = CreateSolidBrush(th->workspace_bg);
    FillRect(mem, &rc_bg, br_ws);
    DeleteObject(br_ws);

    // 1. Measure Segment Tab Widths via ZuPather Rule (Text width + 18px padding)
    int seg1_w = 88;
    int seg2_w = 84;
    if (g_ui_state.font_primary_bold) {
        HFONT old_f = (HFONT)SelectObject(mem, g_ui_state.font_primary_bold);
        SIZE sz_p = {0}, sz_f = {0};
        GetTextExtentPoint32A(mem, "Patch-Only", 10, &sz_p);
        GetTextExtentPoint32A(mem, "Full-Game", 9, &sz_f);
        SelectObject(mem, old_f);
        if (sz_p.cx > 0) seg1_w = sz_p.cx + 18;
        if (sz_f.cx > 0) seg2_w = sz_f.cx + 18;
    }

    // =========================================================================
    // 2. Declarative Layout via Nic Barker's Clay Engine (Entire Window)
    // =========================================================================
    Clay_SetLayoutDimensions((Clay_Dimensions){ (float)w, (float)h });
    Clay_BeginLayout();
    CLAY(CLAY_ID("ZCRoot"), {
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = { CLAY_SIZING_FIXED((float)w), CLAY_SIZING_FIXED((float)h) }
        }
    }) {
        // Toolbar Strip (Height: 40px, Left/Right Pad: 8px, Top Pad: 5px, Height: 26px - Exact ZuPather Parity)
        CLAY(CLAY_ID("ZCToolbar"), {
            .layout = {
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(40) },
                .padding = { 8, 8, 5, 9 },
                .childGap = 16
            }
        }) {
            CLAY(CLAY_ID("ZCSegGroup"), {
                .layout = {
                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                    .sizing = { CLAY_SIZING_FIT(), CLAY_SIZING_FIXED(26) },
                    .childGap = 0
                }
            }) {
                CLAY(CLAY_ID("ZCSegPatchOnly"), {
                    .layout = { .sizing = { CLAY_SIZING_FIXED((float)seg1_w), CLAY_SIZING_FIXED(26) } }
                }) {}
                CLAY(CLAY_ID("ZCSegFullGame"), {
                    .layout = { .sizing = { CLAY_SIZING_FIXED((float)seg2_w), CLAY_SIZING_FIXED(26) } }
                }) {}
            }
            CLAY(CLAY_ID("ZCToolbarHint"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(26) },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {}
        }

        // Main Content Area (ZuPather Parity: 18px side padding, 16px vertical padding, 10px childGap)
        CLAY(CLAY_ID("ZCContent"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
                .padding = { 18, 18, 16, 16 },
                .childGap = 10
            }
        }) {
            // Header Row (38px)
            CLAY(CLAY_ID("ZCHeader"), {
                .layout = {
                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(38) },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY(CLAY_ID("ZCHeaderTitles"), {
                    .layout = {
                        .layoutDirection = CLAY_TOP_TO_BOTTOM,
                        .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(38) },
                        .childGap = 1
                    }
                }) {}
            }

        // Card 1: Configuration Card (PATCH CONFIGURATION - 365px)
        CLAY(CLAY_ID("ZCCardConfig"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(365) },
                .padding = { 14, 14, 28, 10 },
                .childGap = 6
            }
        }) {
            // Row 1: Game Folder
            CLAY(CLAY_ID("ZCRowFolder"), {
                .layout = {
                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(24) },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY(CLAY_ID("ZCLblFolder"), { .layout = { .sizing = { CLAY_SIZING_FIXED(100), CLAY_SIZING_FIXED(24) } } }) {}
                CLAY(CLAY_ID("ZCInputDir"), { .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(24) } } }) {}
                CLAY(CLAY_ID("ZCBtnBrowse"), { .layout = { .sizing = { CLAY_SIZING_FIXED(78), CLAY_SIZING_FIXED(24) } } }) {}
                CLAY(CLAY_ID("ZCBadgeStatus"), { .layout = { .sizing = { CLAY_SIZING_FIXED(68), CLAY_SIZING_FIXED(24) } } }) {}
            }

            // Row 2: Resolution (ZuPather Dropdown Combobox + Slim Inline W x H Inputs)
            CLAY(CLAY_ID("ZCRowRes"), {
                .layout = {
                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(24) },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY(CLAY_ID("ZCLblRes"), { .layout = { .sizing = { CLAY_SIZING_FIXED(100), CLAY_SIZING_FIXED(24) } } }) {}
                CLAY(CLAY_ID("ZCComboRes"), { .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(24) } } }) {}
                CLAY(CLAY_ID("ZCInputW"), { .layout = { .sizing = { CLAY_SIZING_FIXED(66), CLAY_SIZING_FIXED(24) } } }) {}
                CLAY(CLAY_ID("ZCLblX"), { .layout = { .sizing = { CLAY_SIZING_FIXED(4), CLAY_SIZING_FIXED(24) } } }) {}
                CLAY(CLAY_ID("ZCInputH"), { .layout = { .sizing = { CLAY_SIZING_FIXED(66), CLAY_SIZING_FIXED(24) } } }) {}
            }

            // Row 3: Ball Spheres (ZuPather Dropdown Combobox)
            CLAY(CLAY_ID("ZCRowSpheres"), {
                .layout = {
                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(24) },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY(CLAY_ID("ZCLblSpheres"), { .layout = { .sizing = { CLAY_SIZING_FIXED(100), CLAY_SIZING_FIXED(24) } } }) {}
                CLAY(CLAY_ID("ZCComboSpheres"), { .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(24) } } }) {}
            }

            // Row 4: Components Header & Legend & Actions (22px)
            CLAY(CLAY_ID("ZCRowCompHeader"), {
                .layout = {
                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(22) },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY(CLAY_ID("ZCLblComp"), { .layout = { .sizing = { CLAY_SIZING_FIXED(120), CLAY_SIZING_FIXED(22) } } }) {}
                CLAY(CLAY_ID("ZCLegendArea"), { .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(22) } } }) {}
                CLAY(CLAY_ID("ZCBtnCompCheckAll"), { .layout = { .sizing = { CLAY_SIZING_FIXED(74), CLAY_SIZING_FIXED(20) } } }) {}
                CLAY(CLAY_ID("ZCBtnCompDeselAll"), { .layout = { .sizing = { CLAY_SIZING_FIXED(84), CLAY_SIZING_FIXED(20) } } }) {}
            }

            // Row 5: Checklist Box (s_rc_comp_box) (185px)
            CLAY(CLAY_ID("ZCCompBox"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(185) }
                }
            }) {}

            // Row 6: Live Tooltip / Dependency Info Bar (20px)
            CLAY(CLAY_ID("ZCCompTooltip"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(20) }
                }
            }) {}
        }

        // Card 2: DIAGNOSTIC CONSOLE (Grow)
        CLAY(CLAY_ID("ZCCardConsole"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() },
                .padding = { 14, 14, 28, 10 }
            }
        }) {
            CLAY(CLAY_ID("ZCConsoleBox"), {
                .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_GROW() } }
            }) {}
        }

        // Footer Action Row
        CLAY(CLAY_ID("ZCFooter"), {
            .layout = {
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(28) },
                .childGap = 8,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY(CLAY_ID("ZCStatusArea"), { .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(24) } } }) {}
            CLAY(CLAY_ID("ZCBtnRestore"), { .layout = { .sizing = { CLAY_SIZING_FIXED(116), CLAY_SIZING_FIXED(28) } } }) {}
            CLAY(CLAY_ID("ZCBtnLaunch"), { .layout = { .sizing = { CLAY_SIZING_FIXED(108), CLAY_SIZING_FIXED(28) } } }) {}
            CLAY(CLAY_ID("ZCBtnPatch"), { .layout = { .sizing = { CLAY_SIZING_FIXED(142), CLAY_SIZING_FIXED(28) } } }) {}
        }
        } // end ZCContent
    } // end ZCRoot
    Clay_EndLayout(0);

    // =========================================================================
    // 3. Extract Computed Layout Rectangles directly from Clay
    // =========================================================================
    s_rc_toolbar = zc_get_clay_rect(CLAY_ID("ZCToolbar"));
    s_rc_seg_patch_only = zc_get_clay_rect(CLAY_ID("ZCSegPatchOnly"));
    s_rc_seg_full_game = zc_get_clay_rect(CLAY_ID("ZCSegFullGame"));
    RECT rc_tb_hint = zc_get_clay_rect(CLAY_ID("ZCToolbarHint"));

    RECT rc_header = zc_get_clay_rect(CLAY_ID("ZCHeader"));
    s_rc_btn_theme = (RECT){ 0, 0, 0, 0 };
    RECT rc_card_config = zc_get_clay_rect(CLAY_ID("ZCCardConfig"));

    RECT rc_lbl_folder = zc_get_clay_rect(CLAY_ID("ZCLblFolder"));
    s_rc_input_dir = zc_get_clay_rect(CLAY_ID("ZCInputDir"));
    s_rc_btn_browse = zc_get_clay_rect(CLAY_ID("ZCBtnBrowse"));
    s_rc_badge_status = zc_get_clay_rect(CLAY_ID("ZCBadgeStatus"));

    RECT rc_lbl_res = zc_get_clay_rect(CLAY_ID("ZCLblRes"));
    s_rc_combo_res = zc_get_clay_rect(CLAY_ID("ZCComboRes"));
    s_rc_input_w = zc_get_clay_rect(CLAY_ID("ZCInputW"));
    s_rc_lbl_x = zc_get_clay_rect(CLAY_ID("ZCLblX"));
    s_rc_input_h = zc_get_clay_rect(CLAY_ID("ZCInputH"));

    RECT rc_lbl_spheres = zc_get_clay_rect(CLAY_ID("ZCLblSpheres"));
    s_rc_combo_spheres = zc_get_clay_rect(CLAY_ID("ZCComboSpheres"));

    RECT rc_lbl_comp = zc_get_clay_rect(CLAY_ID("ZCLblComp"));
    RECT rc_legend_area = zc_get_clay_rect(CLAY_ID("ZCLegendArea"));
    s_rc_btn_comp_check_all = zc_get_clay_rect(CLAY_ID("ZCBtnCompCheckAll"));
    s_rc_btn_comp_desel_all = zc_get_clay_rect(CLAY_ID("ZCBtnCompDeselAll"));
    s_rc_comp_box = zc_get_clay_rect(CLAY_ID("ZCCompBox"));
    s_rc_comp_tooltip = zc_get_clay_rect(CLAY_ID("ZCCompTooltip"));

    s_rc_log_card = zc_get_clay_rect(CLAY_ID("ZCCardConsole"));
    RECT rc_console_box = zc_get_clay_rect(CLAY_ID("ZCConsoleBox"));

    RECT rc_status_area = zc_get_clay_rect(CLAY_ID("ZCStatusArea"));
    s_rc_btn_restore = zc_get_clay_rect(CLAY_ID("ZCBtnRestore"));
    s_rc_btn_launch = zc_get_clay_rect(CLAY_ID("ZCBtnLaunch"));
    s_rc_btn_patch = zc_get_clay_rect(CLAY_ID("ZCBtnPatch"));

    // =========================================================================
    // 3b. Render Sub-Toolbar Strip & Segmented Switch (Exact ZuPather Parity)
    // =========================================================================
    HBRUSH br_tb = CreateSolidBrush(th->bar_bg);
    FillRect(mem, &s_rc_toolbar, br_tb);
    DeleteObject(br_tb);
    SetBkMode(mem, TRANSPARENT);

    // Sub-Toolbar Bottom Border (y=39)
    HPEN pen_sep = CreatePen(PS_SOLID, 1, th->bar_border);
    HPEN old_sep_pen = (HPEN)SelectObject(mem, pen_sep);
    MoveToEx(mem, 0, s_rc_toolbar.bottom - 1, NULL);
    LineTo(mem, w, s_rc_toolbar.bottom - 1);
    SelectObject(mem, old_sep_pen);
    DeleteObject(pen_sep);

    // Segmented Switch Tabs (Patch-Only | Full-Game)
    bool is_patch_active = !g_ui_state.full_game_mode;
    bool is_full_active  = g_ui_state.full_game_mode;
    bool is_hov_patch = pt_in_rc(&s_rc_seg_patch_only, g_ui_state.mouse_x, g_ui_state.mouse_y);
    bool is_hov_full  = pt_in_rc(&s_rc_seg_full_game, g_ui_state.mouse_x, g_ui_state.mouse_y);

    RECT rc_group = { s_rc_seg_patch_only.left, s_rc_seg_patch_only.top, s_rc_seg_full_game.right, s_rc_seg_full_game.bottom };

    draw_zupather_segment(mem, &s_rc_seg_patch_only, "Patch-Only", is_patch_active, is_hov_patch, th, is_dark, g_ui_state.font_primary_regular);
    draw_zupather_segment(mem, &s_rc_seg_full_game, "Full-Game", is_full_active, is_hov_full, th, is_dark, g_ui_state.font_primary_regular);

    // 1px border around the inactive tab only (preserves clean active accent tab)
    HPEN div_pen = CreatePen(PS_SOLID, 1, th->btn_border);
    HPEN old_div = (HPEN)SelectObject(mem, div_pen);

    if (is_patch_active) {
        // Full-Game tab is inactive: draw top, right, and bottom border (flush at bottom - 1)
        MoveToEx(mem, s_rc_seg_full_game.left, s_rc_seg_full_game.top, NULL);
        LineTo(mem, s_rc_seg_full_game.right, s_rc_seg_full_game.top);
        MoveToEx(mem, s_rc_seg_full_game.right - 1, s_rc_seg_full_game.top, NULL);
        LineTo(mem, s_rc_seg_full_game.right - 1, s_rc_seg_full_game.bottom);
        MoveToEx(mem, s_rc_seg_full_game.left, s_rc_seg_full_game.bottom - 1, NULL);
        LineTo(mem, s_rc_seg_full_game.right, s_rc_seg_full_game.bottom - 1);
    } else {
        // Patch-Only tab is inactive: draw top, left, and bottom border (flush at bottom - 1)
        MoveToEx(mem, s_rc_seg_patch_only.left, s_rc_seg_patch_only.top, NULL);
        LineTo(mem, s_rc_seg_patch_only.right, s_rc_seg_patch_only.top);
        MoveToEx(mem, s_rc_seg_patch_only.left, s_rc_seg_patch_only.top, NULL);
        LineTo(mem, s_rc_seg_patch_only.left, s_rc_seg_patch_only.bottom);
        MoveToEx(mem, s_rc_seg_patch_only.left, s_rc_seg_patch_only.bottom - 1, NULL);
        LineTo(mem, s_rc_seg_patch_only.right, s_rc_seg_patch_only.bottom - 1);
    }

    SelectObject(mem, old_div);
    DeleteObject(div_pen);

    // Sub-Toolbar Status Hint (guaranteed safe margin, zero overlap)
    if (w >= 650 && rc_tb_hint.right > rc_tb_hint.left) {
        SelectObject(mem, g_ui_state.font_primary_regular);
        SetTextColor(mem, th->text_dim);
        const char *tb_hint_txt = g_ui_state.full_game_mode
            ? (g_ui_state.is_lite
               ? "Full-Game: Standard Zuma Deluxe 640x480 experience with bundled custom levels (1-1 to 1-6)"
               : "Full-Game: Standard 1200x675 experience with bundled custom levels (1-1 to 1-6)")
            : "Patch-Only: Freely customize resolutions, ball spheres, and select individual patch components";
        DrawTextA(mem, tb_hint_txt, -1, &rc_tb_hint, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }

    // =========================================================================
    // 4. Render Header
    // =========================================================================
    SetBkMode(mem, TRANSPARENT);
    SelectObject(mem, g_ui_state.font_title_bold);
    SetTextColor(mem, th->text_primary);
    const char *title_text = g_ui_state.is_lite ? "ZuCompleluxe Lite" : "ZuCompleluxe";
    TextOutA(mem, rc_header.left, rc_header.top, title_text, strlen(title_text));

    SIZE sz_title;
    GetTextExtentPoint32A(mem, title_text, strlen(title_text), &sz_title);
    RECT rc_ver = { rc_header.left + sz_title.cx + 8, rc_header.top + 2, rc_header.left + sz_title.cx + 52, rc_header.top + 20 };
    HBRUSH br_ver = CreateSolidBrush(is_dark ? RGB(45, 52, 65) : RGB(218, 224, 235));
    HPEN pen_ver = CreatePen(PS_SOLID, 1, th->card_border);
    HBRUSH old_br = (HBRUSH)SelectObject(mem, br_ver);
    HPEN old_pen = (HPEN)SelectObject(mem, pen_ver);
    RoundRect(mem, rc_ver.left, rc_ver.top, rc_ver.right, rc_ver.bottom, 4, 4);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_ver);
    DeleteObject(pen_ver);
    SelectObject(mem, g_ui_state.font_mono_bold);
    SetTextColor(mem, th->text_accent_blue);
    DrawTextA(mem, "v0.7", -1, &rc_ver, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Subtitle (Unified General Identity)
    SelectObject(mem, g_ui_state.font_primary_regular);
    SetTextColor(mem, th->text_secondary);
    const char *sub_text = "Zuma Deluxe Modding & Expansion Patcher";
    TextOutA(mem, rc_header.left, rc_header.top + 24, sub_text, strlen(sub_text));

    // =========================================================================
    // 5. Render Card 1: PATCH CONFIGURATION
    // =========================================================================
    draw_zupather_card(mem, rc_card_config.left, rc_card_config.top,
                       rc_card_config.right - rc_card_config.left,
                       rc_card_config.bottom - rc_card_config.top,
                       "PATCH CONFIGURATION", th, is_dark);

    // Row 1: Game Folder
    SelectObject(mem, g_ui_state.font_primary_regular);
    SetTextColor(mem, th->text_secondary);
    DrawTextA(mem, "Game Folder:", -1, &rc_lbl_folder, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    HBRUSH br_dbox = CreateSolidBrush(is_dark ? RGB(20, 22, 27) : RGB(244, 247, 252));
    HPEN pen_dbox = CreatePen(PS_SOLID, 1, th->btn_border);
    old_br = (HBRUSH)SelectObject(mem, br_dbox);
    old_pen = (HPEN)SelectObject(mem, pen_dbox);
    RoundRect(mem, s_rc_input_dir.left, s_rc_input_dir.top, s_rc_input_dir.right, s_rc_input_dir.bottom, 4, 4);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_dbox);
    DeleteObject(pen_dbox);

    RECT rc_dir_text = { s_rc_input_dir.left + 8, s_rc_input_dir.top, s_rc_input_dir.right - 8, s_rc_input_dir.bottom };
    SelectObject(mem, g_ui_state.font_mono_regular);
    SetTextColor(mem, th->text_primary);
    DrawTextA(mem, g_ui_state.zuma_dir, -1, &rc_dir_text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);

    draw_zupather_button(mem, &s_rc_btn_browse, "Browse...", false,
                         pt_in_rc(&s_rc_btn_browse, g_ui_state.mouse_x, g_ui_state.mouse_y) && g_ui_state.mouse_down,
                         pt_in_rc(&s_rc_btn_browse, g_ui_state.mouse_x, g_ui_state.mouse_y), false, th, g_ui_state.font_primary_regular);

    COLORREF badge_col = g_ui_state.is_valid_dir ? (g_ui_state.is_patched ? th->text_accent_blue : th->text_accent_green) : th->text_accent_red;
    HBRUSH br_sbadge = CreateSolidBrush(badge_col);
    HPEN pen_sbadge = CreatePen(PS_SOLID, 1, badge_col);
    old_br = (HBRUSH)SelectObject(mem, br_sbadge);
    old_pen = (HPEN)SelectObject(mem, pen_sbadge);
    RoundRect(mem, s_rc_badge_status.left, s_rc_badge_status.top, s_rc_badge_status.right, s_rc_badge_status.bottom, 4, 4);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_sbadge);
    DeleteObject(pen_sbadge);

    COLORREF badge_txt_col = g_ui_state.is_valid_dir ? (is_dark ? RGB(12, 15, 20) : RGB(255, 255, 255)) : RGB(255, 255, 255);
    SetTextColor(mem, badge_txt_col);
    SelectObject(mem, g_ui_state.font_primary_bold);
    const char *status_str = g_ui_state.is_valid_dir ? (g_ui_state.is_patched ? "PATCHED" : "READY") : "INVALID";
    DrawTextA(mem, status_str, -1, &s_rc_badge_status, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Row 2: Resolution (ZuPather Dropdown Combobox + Slim Inline W x H Inputs)
    SelectObject(mem, g_ui_state.font_primary_regular);
    SetTextColor(mem, th->text_secondary);
    DrawTextA(mem, "Resolution:", -1, &rc_lbl_res, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    bool is_locked_mode = g_ui_state.full_game_mode;

    char res_display_str[128];
    if (is_locked_mode) {
        if (g_ui_state.is_lite) {
            snprintf(res_display_str, sizeof(res_display_str), "640x480 - Zuma Deluxe (Vanilla 4:3) [Locked]");
        } else {
            snprintf(res_display_str, sizeof(res_display_str), "1200x675 - Zuma Compleluxe (16:9 HD) [Locked]");
        }
    } else {
        if (g_ui_state.res_preset == ZC_RES_PRESET_640x480) {
            snprintf(res_display_str, sizeof(res_display_str), "1. Vanilla Default (640x480) [Default]");
        } else if (g_ui_state.res_preset == ZC_RES_PRESET_1200x675) {
            snprintf(res_display_str, sizeof(res_display_str), "2. Zuma Compleluxe Standard (1200x675)");
        } else {
            snprintf(res_display_str, sizeof(res_display_str), "3. Custom Resolution (%d x %d)", g_ui_state.custom_w, g_ui_state.custom_h);
        }
    }
    bool is_hov_res = pt_in_rc(&s_rc_combo_res, g_ui_state.mouse_x, g_ui_state.mouse_y) && !is_locked_mode;
    draw_zupather_combobox(mem, s_rc_combo_res, res_display_str, is_dark, (!is_locked_mode && g_ui_state.open_dropdown == ZC_DROPDOWN_RES), is_hov_res, is_locked_mode);

    draw_zupather_num_input(mem, s_rc_input_w, g_ui_state.custom_w, g_ui_state.editing_custom_w, g_ui_state.edit_buf, is_dark, th, is_locked_mode);

    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, is_locked_mode ? th->text_dim : th->text_secondary);
    SelectObject(mem, g_ui_state.font_primary_regular);
    DrawTextA(mem, "x", -1, &s_rc_lbl_x, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    draw_zupather_num_input(mem, s_rc_input_h, g_ui_state.custom_h, g_ui_state.editing_custom_h, g_ui_state.edit_buf, is_dark, th, is_locked_mode);

    // Row 3: Ball Spheres (ZuPather Dropdown Combobox + Engine Status Badge)
    SelectObject(mem, g_ui_state.font_primary_regular);
    SetTextColor(mem, th->text_secondary);
    DrawTextA(mem, "Ball Spheres:", -1, &rc_lbl_spheres, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const char *sph_display_str = "Not Applicable (Lite Edition - 6 Vanilla Spheres)";
    bool is_single_choice_sph = g_ui_state.is_lite;
    if (is_locked_mode) {
        if (!g_ui_state.is_lite) {
            sph_display_str = "Zuma Compleluxe Standard Assets [Locked]";
        }
        is_single_choice_sph = true;
    } else {
        if (!g_ui_state.is_lite) {
            sph_display_str = g_ui_state.official_spheres ?
                "1. Official Handcrafted Extra Spheres (High Quality GIF) [Default]" :
                "2. Legacy Algorithmic Color Transformation (Palette LUT GIF)";
            is_single_choice_sph = false;
        }
    }
    bool is_hov_sph = pt_in_rc(&s_rc_combo_spheres, g_ui_state.mouse_x, g_ui_state.mouse_y) && !is_single_choice_sph;
    draw_zupather_combobox(mem, s_rc_combo_spheres, sph_display_str, is_dark, (!is_single_choice_sph && g_ui_state.open_dropdown == ZC_DROPDOWN_SPHERES), is_hov_sph, is_single_choice_sph);

    // Row 4: Components Header & Legend & Actions
    SelectObject(mem, g_ui_state.font_primary_regular);
    SetTextColor(mem, th->text_secondary);
    DrawTextA(mem, "Patch Components:", -1, &rc_lbl_comp, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Legend Badges
    int leg_x = rc_legend_area.left;
    int leg_y = rc_legend_area.top + (rc_legend_area.bottom - rc_legend_area.top) / 2 - 4;
    SelectObject(mem, g_ui_state.font_mono_regular);

    #define DRAW_LEGEND_ITEM(col, txt, is_dash) do { \
        if (is_dash) { \
            HPEN pen_d = CreatePen(PS_SOLID, 2, col); \
            HPEN old_pd = (HPEN)SelectObject(mem, pen_d); \
            MoveToEx(mem, leg_x, leg_y + 4, NULL); \
            LineTo(mem, leg_x + 8, leg_y + 4); \
            SelectObject(mem, old_pd); \
            DeleteObject(pen_d); \
        } else { \
            HBRUSH br_l = CreateSolidBrush(col); \
            HPEN pen_l = CreatePen(PS_SOLID, 1, col); \
            HBRUSH ob_l = (HBRUSH)SelectObject(mem, br_l); \
            HPEN op_l = (HPEN)SelectObject(mem, pen_l); \
            RoundRect(mem, leg_x, leg_y, leg_x + 8, leg_y + 8, 2, 2); \
            SelectObject(mem, ob_l); \
            SelectObject(mem, op_l); \
            DeleteObject(br_l); \
            DeleteObject(pen_l); \
        } \
        RECT rc_lt = { leg_x + 11, rc_legend_area.top, leg_x + 120, rc_legend_area.bottom }; \
        SetTextColor(mem, th->text_dim); \
        DrawTextA(mem, txt, -1, &rc_lt, DT_LEFT | DT_VCENTER | DT_SINGLELINE); \
        SIZE sz; \
        GetTextExtentPoint32A(mem, txt, (int)strlen(txt), &sz); \
        leg_x += sz.cx + 15; \
    } while(0)

    DRAW_LEGEND_ITEM(zc_get_comp_color(ZC_COMP_TYPE_CORE, false, is_dark), "Core", false);
    DRAW_LEGEND_ITEM(zc_get_comp_color(ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, is_dark), "Dependent", false);
    DRAW_LEGEND_ITEM(zc_get_comp_color(ZC_COMP_TYPE_DEPENDENT_VISUAL, false, is_dark), "Companion", false);
    DRAW_LEGEND_ITEM(zc_get_comp_color(ZC_COMP_TYPE_OPTIONAL, false, is_dark), "Optional", false);
    if (g_ui_state.is_lite) {
        DRAW_LEGEND_ITEM(zc_get_comp_color(ZC_COMP_TYPE_OPTIONAL, true, is_dark), "Omitted", true);
    }
    #undef DRAW_LEGEND_ITEM

    draw_zupather_button(mem, &s_rc_btn_comp_check_all, "Check All", false,
                         pt_in_rc(&s_rc_btn_comp_check_all, g_ui_state.mouse_x, g_ui_state.mouse_y) && g_ui_state.mouse_down,
                         pt_in_rc(&s_rc_btn_comp_check_all, g_ui_state.mouse_x, g_ui_state.mouse_y), is_locked_mode, th, g_ui_state.font_primary_regular);
    draw_zupather_button(mem, &s_rc_btn_comp_desel_all, "Deselect All", false,
                         pt_in_rc(&s_rc_btn_comp_desel_all, g_ui_state.mouse_x, g_ui_state.mouse_y) && g_ui_state.mouse_down,
                         pt_in_rc(&s_rc_btn_comp_desel_all, g_ui_state.mouse_x, g_ui_state.mouse_y), is_locked_mode, th, g_ui_state.font_primary_regular);

    // Row 5: Checklist Box (s_rc_comp_box) & Scrollbar
    HBRUSH br_cbox_bg = CreateSolidBrush(is_dark ? RGB(18, 20, 25) : RGB(244, 246, 250));
    HPEN pen_cbox_b = CreatePen(PS_SOLID, 1, is_dark ? RGB(42, 48, 60) : RGB(218, 222, 230));
    old_br = (HBRUSH)SelectObject(mem, br_cbox_bg);
    old_pen = (HPEN)SelectObject(mem, pen_cbox_b);
    RoundRect(mem, s_rc_comp_box.left, s_rc_comp_box.top, s_rc_comp_box.right, s_rc_comp_box.bottom, 4, 4);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_cbox_bg);
    DeleteObject(pen_cbox_b);

    int box_inner_w = (s_rc_comp_box.right - s_rc_comp_box.left) - 14;
    int item_h = 20;
    int total_content_h = zc_comp_get_total_content_h();
    int box_h = s_rc_comp_box.bottom - s_rc_comp_box.top;
    int max_comp_scroll = zc_comp_get_max_scroll();
    if (g_ui_state.comp_scroll_y > max_comp_scroll) g_ui_state.comp_scroll_y = max_comp_scroll;
    if (g_ui_state.comp_scroll_y < 0) g_ui_state.comp_scroll_y = 0;

    int cur_y = s_rc_comp_box.top + 2 - g_ui_state.comp_scroll_y;
    for (int c = 0; c < ZC_COMP_CAT_COUNT; ++c) {
        s_rc_comp_cat_headers[c] = (RECT){ s_rc_comp_box.left + 2, cur_y, s_rc_comp_box.left + 2 + box_inner_w, cur_y + item_h };
        s_rc_comp_cat_all[c]    = (RECT){ s_rc_comp_cat_headers[c].right - 68, cur_y + 1, s_rc_comp_cat_headers[c].right - 36, cur_y + item_h - 1 };
        s_rc_comp_cat_none[c]   = (RECT){ s_rc_comp_cat_headers[c].right - 32, cur_y + 1, s_rc_comp_cat_headers[c].right - 4, cur_y + item_h - 1 };
        cur_y += item_h;

        for (int i = s_comp_cats[c].start_idx; i < s_comp_cats[c].start_idx + s_comp_cats[c].count; ++i) {
            s_rc_comp_items[i] = (RECT){ s_rc_comp_box.left + 2, cur_y, s_rc_comp_box.left + 2 + box_inner_w, cur_y + item_h };
            cur_y += item_h;
        }
    }

    // Clip rendering inside s_rc_comp_box
    HRGN rgn_clip = CreateRectRgn(s_rc_comp_box.left + 1, s_rc_comp_box.top + 1, s_rc_comp_box.right - 12, s_rc_comp_box.bottom - 1);
    SelectClipRgn(mem, rgn_clip);

    for (int c = 0; c < ZC_COMP_CAT_COUNT; ++c) {
        RECT r_cat = s_rc_comp_cat_headers[c];
        if (r_cat.bottom > s_rc_comp_box.top && r_cat.top < s_rc_comp_box.bottom) {
            HBRUSH br_cat = CreateSolidBrush(is_dark ? RGB(28, 32, 42) : RGB(228, 233, 242));
            FillRect(mem, &r_cat, br_cat);
            DeleteObject(br_cat);

            bool is_cat3_omitted = (c == 3 && g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480);
            const char *cat_title = s_comp_cats[c].title;
            char cat_title_buf[128];
            if (is_cat3_omitted) {
                snprintf(cat_title_buf, sizeof(cat_title_buf),
                         "imagescustomres/ (Omitted — native images/ already match 640x480)");
                cat_title = cat_title_buf;
            }

            RECT rc_txt = { r_cat.left + 8, r_cat.top, s_rc_comp_cat_all[c].left - 4, r_cat.bottom };
            SelectObject(mem, g_ui_state.font_primary_bold);
            SetTextColor(mem, (is_locked_mode || is_cat3_omitted) ? th->text_dim : th->text_accent_blue);
            DrawTextA(mem, cat_title, -1, &rc_txt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

            bool cat_btn_locked = is_locked_mode || is_cat3_omitted;
            bool all_hov = pt_in_rc(&s_rc_comp_cat_all[c], g_ui_state.mouse_x, g_ui_state.mouse_y) && pt_in_rc(&s_rc_comp_box, g_ui_state.mouse_x, g_ui_state.mouse_y);
            bool none_hov = pt_in_rc(&s_rc_comp_cat_none[c], g_ui_state.mouse_x, g_ui_state.mouse_y) && pt_in_rc(&s_rc_comp_box, g_ui_state.mouse_x, g_ui_state.mouse_y);
            draw_zupather_button(mem, &s_rc_comp_cat_all[c], "All", false, all_hov && g_ui_state.mouse_down && !cat_btn_locked, all_hov && !cat_btn_locked, cat_btn_locked, th, g_ui_state.font_mono_regular);
            draw_zupather_button(mem, &s_rc_comp_cat_none[c], "None", false, none_hov && g_ui_state.mouse_down && !cat_btn_locked, none_hov && !cat_btn_locked, cat_btn_locked, th, g_ui_state.font_mono_regular);
        }

        for (int i = s_comp_cats[c].start_idx; i < s_comp_cats[c].start_idx + s_comp_cats[c].count; ++i) {
            RECT r_item = s_rc_comp_items[i];
            if (r_item.bottom <= s_rc_comp_box.top || r_item.top >= s_rc_comp_box.bottom) continue;

            bool is_hov = pt_in_rc(&r_item, g_ui_state.mouse_x, g_ui_state.mouse_y) && pt_in_rc(&s_rc_comp_box, g_ui_state.mouse_x, g_ui_state.mouse_y);
            if (is_hov) {
                HBRUSH br_ihov = CreateSolidBrush(is_dark ? RGB(32, 37, 48) : RGB(232, 237, 246));
                FillRect(mem, &r_item, br_ihov);
                DeleteObject(br_ihov);
            }

            bool is_omitted = zc_ui_is_comp_omitted(i);
            bool is_omitted_640 = (g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480 && g_comp_metas[i].category == 3);
            bool is_omitted_lite = (g_ui_state.is_lite && g_comp_metas[i].omitted_in_lite);
            bool is_chk = g_ui_state.comp_checked[i];
            bool is_locked = g_ui_state.full_game_mode;

            COLORREF accent_col = zc_get_comp_color(g_comp_metas[i].type, is_omitted, is_dark);

            if (is_locked) {
                // 50% opacity dimming for locked Full-Game mode (ZuPather Parity)
                accent_col = is_dark ? RGB(GetRValue(accent_col)/2, GetGValue(accent_col)/2, GetBValue(accent_col)/2)
                                     : RGB(128 + GetRValue(accent_col)/2, 128 + GetGValue(accent_col)/2, 128 + GetBValue(accent_col)/2);
            }

            // Checkbox rect: 13x13 at left+8, top+3
            RECT rc_cb = { r_item.left + 8, r_item.top + 3, r_item.left + 21, r_item.top + 16 };
            COLORREF cb_bg;
            if (is_omitted) {
                cb_bg = is_dark ? RGB(26, 29, 36) : RGB(230, 233, 238);
            } else if (is_locked) {
                cb_bg = is_dark ? RGB(26, 30, 38) : RGB(232, 236, 242);
            } else if (is_chk) {
                cb_bg = accent_col;
            } else {
                cb_bg = is_dark ? RGB(20, 23, 30) : RGB(255, 255, 255);
            }

            COLORREF cb_border = (is_omitted || is_locked)
                ? (is_dark ? RGB(55, 62, 75) : RGB(175, 182, 192))
                : accent_col;

            HBRUSH br_cb = CreateSolidBrush(cb_bg);
            HPEN pen_cb = CreatePen(PS_SOLID, 1, cb_border);
            HBRUSH old_br_cb = (HBRUSH)SelectObject(mem, br_cb);
            HPEN old_pen_cb = (HPEN)SelectObject(mem, pen_cb);
            RoundRect(mem, rc_cb.left, rc_cb.top, rc_cb.right, rc_cb.bottom, 3, 3);
            SelectObject(mem, old_br_cb);
            SelectObject(mem, old_pen_cb);
            DeleteObject(br_cb);
            DeleteObject(pen_cb);

            if (is_omitted) {
                // 50% opacity horizontal dash '-'
                HPEN pen_dash = CreatePen(PS_SOLID, 2, accent_col);
                HPEN old_pd = (HPEN)SelectObject(mem, pen_dash);
                MoveToEx(mem, rc_cb.left + 3, rc_cb.top + 6, NULL);
                LineTo(mem, rc_cb.right - 3, rc_cb.top + 6);
                SelectObject(mem, old_pd);
                DeleteObject(pen_dash);
            } else if (is_chk) {
                // Checkmark (dimmed if locked)
                COLORREF chk_col = is_locked ? (is_dark ? RGB(110, 120, 136) : RGB(150, 158, 170)) : RGB(255, 255, 255);
                HPEN pen_chk = CreatePen(PS_SOLID, 2, chk_col);
                HPEN old_pc = (HPEN)SelectObject(mem, pen_chk);
                MoveToEx(mem, rc_cb.left + 3, rc_cb.top + 6, NULL);
                LineTo(mem, rc_cb.left + 5, rc_cb.top + 9);
                LineTo(mem, rc_cb.right - 3, rc_cb.top + 3);
                SelectObject(mem, old_pc);
                DeleteObject(pen_chk);
            }

            // Component Title Label
            RECT rc_lbl = { rc_cb.right + 8, r_item.top, r_item.right - 146, r_item.bottom };
            SelectObject(mem, g_ui_state.font_primary_regular);
            COLORREF txt_col = (is_omitted || is_locked) ? th->text_dim : th->text_primary;
            SetTextColor(mem, txt_col);
            DrawTextA(mem, g_comp_metas[i].name, -1, &rc_lbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

            // Badge / Target Dir on Right
            RECT rc_tag = { r_item.right - 140, r_item.top, r_item.right - 6, r_item.bottom };
            SelectObject(mem, g_ui_state.font_mono_regular);
            SetTextColor(mem, th->text_dim);
            if (is_omitted_640) {
                DrawTextA(mem, "[Omitted (640x480)]", -1, &rc_tag, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            } else if (is_omitted_lite) {
                DrawTextA(mem, "[Omitted in Lite]", -1, &rc_tag, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            } else {
                DrawTextA(mem, g_comp_metas[i].cat_name, -1, &rc_tag, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }

    SelectClipRgn(mem, NULL);
    DeleteObject(rgn_clip);

    // Scrollbar Track & Thumb
    int ctrack_x = s_rc_comp_box.right - 10;
    int ctrack_y = s_rc_comp_box.top + 3;
    int ctrack_w = 6;
    int ctrack_h = s_rc_comp_box.bottom - s_rc_comp_box.top - 6;
    s_rc_comp_scroll_track = (RECT){ ctrack_x, ctrack_y, ctrack_x + ctrack_w, ctrack_y + ctrack_h };

    HBRUSH br_ctr = CreateSolidBrush(is_dark ? RGB(25, 28, 35) : RGB(232, 236, 242));
    FillRect(mem, &s_rc_comp_scroll_track, br_ctr);
    DeleteObject(br_ctr);

    if (total_content_h > (box_h - 4) && ctrack_h > 24) {
        float ratio = (float)(box_h - 4) / (float)total_content_h;
        int thumb_h = (int)(ctrack_h * ratio);
        if (thumb_h < 20) thumb_h = 20;
        if (thumb_h > ctrack_h) thumb_h = ctrack_h;

        int thumb_y = ctrack_y;
        if (max_comp_scroll > 0) {
            thumb_y += (int)((float)g_ui_state.comp_scroll_y / (float)max_comp_scroll * (ctrack_h - thumb_h));
        }
        if (thumb_y < ctrack_y) thumb_y = ctrack_y;
        if (thumb_y > ctrack_y + ctrack_h - thumb_h) thumb_y = ctrack_y + ctrack_h - thumb_h;

        s_rc_comp_scroll_thumb = (RECT){ ctrack_x, thumb_y, ctrack_x + ctrack_w, thumb_y + thumb_h };
        bool is_hov_ct = pt_in_rc(&s_rc_comp_scroll_thumb, g_ui_state.mouse_x, g_ui_state.mouse_y);
        COLORREF thumb_col = is_hov_ct ? (is_dark ? RGB(95, 105, 125) : RGB(140, 148, 160)) : (is_dark ? RGB(65, 75, 90) : RGB(175, 182, 195));
        HBRUSH br_cth = CreateSolidBrush(thumb_col);
        HPEN null_p = (HPEN)GetStockObject(NULL_PEN);
        HBRUSH old_b = (HBRUSH)SelectObject(mem, br_cth);
        HPEN old_p = (HPEN)SelectObject(mem, null_p);
        RoundRect(mem, s_rc_comp_scroll_thumb.left, s_rc_comp_scroll_thumb.top, s_rc_comp_scroll_thumb.right, s_rc_comp_scroll_thumb.bottom, 4, 4);
        SelectObject(mem, old_b);
        SelectObject(mem, old_p);
        DeleteObject(br_cth);
    } else {
        s_rc_comp_scroll_thumb = (RECT){ 0, 0, 0, 0 };
    }

    // Row 6: Live Tooltip / Dependency Info Bar (s_rc_comp_tooltip)
    HBRUSH br_tt = CreateSolidBrush(is_dark ? RGB(16, 18, 23) : RGB(236, 240, 246));
    HPEN pen_tt = CreatePen(PS_SOLID, 1, th->card_border);
    old_br = (HBRUSH)SelectObject(mem, br_tt);
    old_pen = (HPEN)SelectObject(mem, pen_tt);
    RoundRect(mem, s_rc_comp_tooltip.left, s_rc_comp_tooltip.top, s_rc_comp_tooltip.right, s_rc_comp_tooltip.bottom, 4, 4);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_tt);
    DeleteObject(pen_tt);

    COLORREF dot_col = th->text_dim;
    const char *tt_text = "Hover over any component for dependency requirements and safety advice.";

    if (g_ui_state.full_game_mode) {
        dot_col = th->text_accent_blue;
        tt_text = "Full-Game Mode Active: Standard Compleluxe configuration with bundled levels (1-1 to 1-6) is locked.";
    } else if (g_ui_state.comp_hovered_idx >= 0 && g_ui_state.comp_hovered_idx < ZC_COMP_COUNT) {
        int idx = g_ui_state.comp_hovered_idx;
        bool is_omitted = zc_ui_is_comp_omitted(idx);
        bool is_omitted_640 = (g_ui_state.custom_w == 640 && g_ui_state.custom_h == 480 && g_comp_metas[idx].category == 3);
        dot_col = zc_get_comp_color(g_comp_metas[idx].type, is_omitted, is_dark);
        if (is_omitted_640) {
            tt_text = "Omitted for 640x480 — imagescustomres/ is not needed because native images/ already match 640x480.";
        } else {
            tt_text = g_comp_metas[idx].tooltip;
        }
    }

    int dot_x = s_rc_comp_tooltip.left + 8;
    int dot_y = s_rc_comp_tooltip.top + (s_rc_comp_tooltip.bottom - s_rc_comp_tooltip.top) / 2 - 3;
    HBRUSH br_dot = CreateSolidBrush(dot_col);
    HPEN pen_dot = CreatePen(PS_SOLID, 1, dot_col);
    old_br = (HBRUSH)SelectObject(mem, br_dot);
    old_pen = (HPEN)SelectObject(mem, pen_dot);
    RoundRect(mem, dot_x, dot_y, dot_x + 7, dot_y + 7, 2, 2);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_dot);
    DeleteObject(pen_dot);

    RECT rc_tt_text = { dot_x + 12, s_rc_comp_tooltip.top, s_rc_comp_tooltip.right - 8, s_rc_comp_tooltip.bottom };
    SelectObject(mem, g_ui_state.font_primary_regular);
    SetTextColor(mem, (g_ui_state.full_game_mode ? th->text_accent_blue : (g_ui_state.comp_hovered_idx >= 0 ? th->text_primary : th->text_dim)));
    DrawTextA(mem, tt_text, -1, &rc_tt_text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    // =========================================================================
    // 6. Render Card 2: DIAGNOSTIC CONSOLE
    // =========================================================================
    draw_zupather_card(mem, s_rc_log_card.left, s_rc_log_card.top,
                       s_rc_log_card.right - s_rc_log_card.left,
                       s_rc_log_card.bottom - s_rc_log_card.top,
                       "DIAGNOSTIC CONSOLE", th, is_dark);

    // Inset Terminal Box
    HBRUSH br_cbox = CreateSolidBrush(is_dark ? RGB(18, 20, 25) : RGB(244, 246, 250));
    HPEN pen_cbox = CreatePen(PS_SOLID, 1, is_dark ? RGB(42, 48, 60) : RGB(218, 222, 230));
    old_br = (HBRUSH)SelectObject(mem, br_cbox);
    old_pen = (HPEN)SelectObject(mem, pen_cbox);
    RoundRect(mem, rc_console_box.left, rc_console_box.top, rc_console_box.right, rc_console_box.bottom, 4, 4);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_cbox);
    DeleteObject(pen_cbox);

    // Inner Log Viewport
    RECT rc_log_inner = { rc_console_box.left + 8, rc_console_box.top + 6, rc_console_box.right - 14, rc_console_box.bottom - 6 };
    int line_h = 16;
    int max_vis_lines = (rc_log_inner.bottom - rc_log_inner.top) / line_h;
    if (max_vis_lines < 1) max_vis_lines = 1;
    g_ui_state.log_vis_lines = max_vis_lines;

    // Draw Log Lines with ZuPather-styled syntax coloring
    SelectObject(mem, g_ui_state.font_mono_regular);
    int draw_y = rc_log_inner.top;
    int start_line = g_ui_state.log_scroll;
    if (start_line < 0) start_line = 0;

    for (int i = start_line; i < g_ui_state.log_count && i < start_line + max_vis_lines; ++i) {
        const char *l = g_ui_state.log_lines[i];
        if (strstr(l, "[ERROR]"))        SetTextColor(mem, th->text_accent_red);
        else if (strstr(l, "[SUCCESS]"))  SetTextColor(mem, th->text_accent_green);
        else if (strstr(l, "[OK]"))       SetTextColor(mem, th->text_accent_green);
        else if (strstr(l, "[WARN]"))     SetTextColor(mem, RGB(229, 192, 123));
        else if (strstr(l, "[PATCH]"))    SetTextColor(mem, th->text_accent_blue);
        else if (strstr(l, "[VERIFY]"))   SetTextColor(mem, th->text_accent_blue);
        else SetTextColor(mem, th->text_secondary);

        TextOutA(mem, rc_log_inner.left, draw_y, l, strlen(l));
        draw_y += line_h;
    }

    // Adaptive Theme Scrollbar (Right side of console)
    int track_x = rc_console_box.right - 10;
    int track_y = rc_console_box.top + 4;
    int track_w = 6;
    int track_h = rc_console_box.bottom - rc_console_box.top - 8;
    s_rc_scroll_track = (RECT){ track_x, track_y, track_x + track_w, track_y + track_h };

    HBRUSH br_track = CreateSolidBrush(is_dark ? RGB(25, 28, 35) : RGB(232, 236, 242));
    FillRect(mem, &s_rc_scroll_track, br_track);
    DeleteObject(br_track);

    int total_lines = g_ui_state.log_count;
    int max_scroll = total_lines - max_vis_lines;
    if (max_scroll < 0) max_scroll = 0;
    if (g_ui_state.log_scroll > max_scroll) g_ui_state.log_scroll = max_scroll;
    if (g_ui_state.log_scroll < 0) g_ui_state.log_scroll = 0;

    if (total_lines > max_vis_lines && track_h > 30) {
        float ratio = (float)max_vis_lines / (float)total_lines;
        int thumb_h = (int)(track_h * ratio);
        if (thumb_h < 24) thumb_h = 24;
        if (thumb_h > track_h) thumb_h = track_h;

        int thumb_y = track_y;
        if (max_scroll > 0) {
            thumb_y += (int)((float)g_ui_state.log_scroll / (float)max_scroll * (track_h - thumb_h));
        }
        // STRICT CLAMPING - Guaranteed to never escape track!
        if (thumb_y < track_y) thumb_y = track_y;
        if (thumb_y > track_y + track_h - thumb_h) thumb_y = track_y + track_h - thumb_h;

        s_rc_scroll_thumb = (RECT){ track_x, thumb_y, track_x + track_w, thumb_y + thumb_h };

        bool is_hov_thumb = pt_in_rc(&s_rc_scroll_thumb, g_ui_state.mouse_x, g_ui_state.mouse_y);
        COLORREF thumb_col = is_hov_thumb ? (is_dark ? RGB(95, 105, 125) : RGB(140, 148, 160)) : (is_dark ? RGB(65, 75, 90) : RGB(175, 182, 195));
        HBRUSH br_thumb = CreateSolidBrush(thumb_col);
        HPEN null_pen = (HPEN)GetStockObject(NULL_PEN);
        HBRUSH old_br_t = (HBRUSH)SelectObject(mem, br_thumb);
        HPEN old_pen_t = (HPEN)SelectObject(mem, null_pen);
        RoundRect(mem, s_rc_scroll_thumb.left, s_rc_scroll_thumb.top, s_rc_scroll_thumb.right, s_rc_scroll_thumb.bottom, 4, 4);
        SelectObject(mem, old_br_t);
        SelectObject(mem, old_pen_t);
        DeleteObject(br_thumb);
    } else {
        s_rc_scroll_thumb = (RECT){ 0, 0, 0, 0 };
    }

    // =========================================================================
    // 7. Render Footer Action Bar
    // =========================================================================
    // Left Status Line: Crisp GDI Vector LED Indicator & Clean ASCII Text
    int led_x = rc_status_area.left + 4;
    int led_y = rc_status_area.top + (rc_status_area.bottom - rc_status_area.top) / 2 - 3;
    COLORREF led_color = th->text_accent_blue;
    const char *line_str = "Ready - Clean Zuma Deluxe installation detected";

    if (g_ui_state.is_patching) {
        led_color = th->text_accent_blue;
        line_str = "Applying patch to Zuma Deluxe...";
    } else if (g_ui_state.is_valid_dir && g_ui_state.is_patched) {
        led_color = th->text_accent_green;
        line_str = "Ready - ZuCompleluxe patch is active";
    } else if (g_ui_state.is_valid_dir) {
        led_color = th->text_accent_blue;
        line_str = "Ready - Clean Zuma Deluxe installation detected";
    } else {
        led_color = th->text_accent_red;
        line_str = "Invalid target - Please select a valid Zuma Deluxe folder";
    }

    HBRUSH br_led = CreateSolidBrush(led_color);
    HPEN pen_led = CreatePen(PS_SOLID, 1, led_color);
    old_br = (HBRUSH)SelectObject(mem, br_led);
    old_pen = (HPEN)SelectObject(mem, pen_led);
    Ellipse(mem, led_x, led_y, led_x + 7, led_y + 7);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_led);
    DeleteObject(pen_led);

    RECT rc_status_text = { led_x + 13, rc_status_area.top, rc_status_area.right, rc_status_area.bottom };
    SelectObject(mem, g_ui_state.font_primary_regular);
    SetTextColor(mem, led_color);
    DrawTextA(mem, line_str, -1, &rc_status_text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Restore Original Button
    draw_zupather_button(mem, &s_rc_btn_restore, "Restore Original", false,
                         pt_in_rc(&s_rc_btn_restore, g_ui_state.mouse_x, g_ui_state.mouse_y) && g_ui_state.mouse_down,
                         pt_in_rc(&s_rc_btn_restore, g_ui_state.mouse_x, g_ui_state.mouse_y), g_ui_state.is_patching, th, g_ui_state.font_primary_regular);

    // Launch Game Button (Green Accent)
    bool can_launch = g_ui_state.is_valid_dir && !g_ui_state.is_patching;
    COLORREF launch_col;
    if (can_launch) {
        if (is_dark) {
            launch_col = pt_in_rc(&s_rc_btn_launch, g_ui_state.mouse_x, g_ui_state.mouse_y) ? RGB(170, 212, 140) : th->text_accent_green;
        } else {
            launch_col = pt_in_rc(&s_rc_btn_launch, g_ui_state.mouse_x, g_ui_state.mouse_y) ? RGB(28, 150, 62) : th->text_accent_green;
        }
    } else {
        launch_col = th->btn_border;
    }
    HBRUSH br_ln = CreateSolidBrush(can_launch ? launch_col : th->card_bg);
    HPEN pen_ln = CreatePen(PS_SOLID, 1, can_launch ? launch_col : th->btn_border);
    old_br = (HBRUSH)SelectObject(mem, br_ln);
    old_pen = (HPEN)SelectObject(mem, pen_ln);
    RoundRect(mem, s_rc_btn_launch.left, s_rc_btn_launch.top, s_rc_btn_launch.right, s_rc_btn_launch.bottom, 4, 4);
    SelectObject(mem, old_br);
    SelectObject(mem, old_pen);
    DeleteObject(br_ln);
    DeleteObject(pen_ln);

    COLORREF launch_txt_col = can_launch ? (is_dark ? RGB(12, 15, 20) : RGB(255, 255, 255)) : th->text_dim;
    SetTextColor(mem, launch_txt_col);
    SelectObject(mem, g_ui_state.font_primary_bold);
    DrawTextA(mem, "Launch Game", -1, &s_rc_btn_launch, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Patch Button (Blue Primary)
    draw_zupather_button(mem, &s_rc_btn_patch, g_ui_state.is_patching ? "Patching..." : "Patch Zuma Deluxe",
                         true, pt_in_rc(&s_rc_btn_patch, g_ui_state.mouse_x, g_ui_state.mouse_y) && g_ui_state.mouse_down,
                         pt_in_rc(&s_rc_btn_patch, g_ui_state.mouse_x, g_ui_state.mouse_y), g_ui_state.is_patching, th, g_ui_state.font_primary_bold);

    // =========================================================================
    // 8. Render Floating Dropdown Popup Lists (Overlays all cards like ZuPather)
    // =========================================================================
    if (g_ui_state.open_dropdown == ZC_DROPDOWN_RES) {
        static const char *s_res_items[3] = {
            "1. Vanilla Default (640x480) [Default]",
            "2. Zuma Compleluxe Standard (1200x675)",
            "3. Custom Resolution (Manual W x H)"
        };
        int sel_idx = 0;
        if (g_ui_state.res_preset == ZC_RES_PRESET_1200x675) sel_idx = 1;
        else if (g_ui_state.res_preset == ZC_RES_PRESET_CUSTOM) sel_idx = 2;

        draw_zupather_dropdown_popup(mem, s_rc_combo_res, s_res_items, 3, sel_idx, g_ui_state.mouse_x, g_ui_state.mouse_y, is_dark, s_rc_menu_res_items);
    } else if (g_ui_state.open_dropdown == ZC_DROPDOWN_SPHERES && !g_ui_state.is_lite) {
        static const char *s_sph_items[2] = {
            "1. Official Handcrafted Extra Spheres (High Quality GIF) [Default]",
            "2. Legacy Algorithmic Color Transformation (Palette LUT GIF)"
        };
        int sel_idx = g_ui_state.official_spheres ? 0 : 1;
        draw_zupather_dropdown_popup(mem, s_rc_combo_spheres, s_sph_items, 2, sel_idx, g_ui_state.mouse_x, g_ui_state.mouse_y, is_dark, s_rc_menu_sph_items);
    }

    // 9. Blit Double Buffer to Screen
    if (hdc) {
        BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    }
}

bool zc_ui_save_screenshot(const char *bmp_path) {
    if (!g_ui_state.mem_bmp || !g_ui_state.mem_dc) return false;
    int w = g_ui_state.window_w;
    int h = g_ui_state.window_h;

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = h; // Standard bottom-up BMP
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    size_t data_size = (size_t)w * h * 4;
    uint8_t *pixels = (uint8_t *)malloc(data_size);
    if (!pixels) return false;

    // A bitmap must NOT be selected into a DC when calling GetDIBits
    HBITMAP dummy = CreateBitmap(1, 1, 1, 1, NULL);
    HBITMAP old_bmp = (HBITMAP)SelectObject(g_ui_state.mem_dc, dummy);

    HDC screen_dc = GetDC(NULL);
    int lines = GetDIBits(screen_dc, g_ui_state.mem_bmp, 0, h, pixels, &bi, DIB_RGB_COLORS);
    ReleaseDC(NULL, screen_dc);

    // Re-select original bitmap
    SelectObject(g_ui_state.mem_dc, old_bmp);
    DeleteObject(dummy);

    if (lines <= 0) {
        free(pixels);
        return false;
    }

    BITMAPFILEHEADER bfh;
    memset(&bfh, 0, sizeof(bfh));
    bfh.bfType = 0x4D42; // "BM"
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + (DWORD)data_size;

    FILE *f = fopen(bmp_path, "wb");
    if (!f) { free(pixels); return false; }
    fwrite(&bfh, sizeof(bfh), 1, f);
    fwrite(&bi.bmiHeader, sizeof(bi.bmiHeader), 1, f);
    fwrite(pixels, 1, data_size, f);
    fclose(f);
    free(pixels);
    return true;
}

/* ========================================================================= */
/* Declarative Notice / Confirm Modal Layout via Clay (100% ZuPather Parity) */
/* ========================================================================= */
bool zc_clay_layout_modal(
    int width,
    int hdr_h,
    int body_h,
    bool has_cancel,
    int btn_w,
    int btn_h,
    ZCClayModalLayout *out_layout
) {
    if (!out_layout) return false;
    memset(out_layout, 0, sizeof(*out_layout));

    if (width <= 0) width = 560;
    if (btn_w <= 0) btn_w = 92;
    if (btn_h <= 0) btn_h = 28;
    if (hdr_h < 24) hdr_h = 24;

    int icon_d = 36;
    int icon_y = 20;
    int icon_x = 22;
    int text_x = icon_x + icon_d + 16;
    int text_r = width - 20;

    int content_bottom = icon_y + hdr_h + 8 + body_h;
    if (content_bottom < icon_y + icon_d) content_bottom = icon_y + icon_d;

    int btn_y = content_bottom + 20;
    int total_h = btn_y + btn_h + 20;

    if (!s_clay_init_done) {
        init_embedded_fonts();
        Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(sizeof(s_clay_arena_mem), s_clay_arena_mem);
        Clay_Dimensions dim = { (float)width, (float)total_h };
        Clay_ErrorHandler err = { clay_error_cb, NULL };
        Clay_Initialize(arena, dim, err);
        Clay_SetMeasureTextFunction(clay_measure_text_cb, NULL);
        s_clay_init_done = true;
    }
    Clay_SetLayoutDimensions((Clay_Dimensions){ (float)width, (float)total_h });

    Clay_BeginLayout();

    CLAY(CLAY_ID("ModalRoot"), {
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = { CLAY_SIZING_FIXED((float)width), CLAY_SIZING_FIXED((float)total_h) },
            .padding = { 20, 20, 20, 20 }
        }
    }) {
        CLAY(CLAY_ID("ModalContentRow"), {
            .layout = {
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
                .childGap = 16
            }
        }) {
            CLAY(CLAY_ID("ModalBadge"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIXED((float)icon_d), CLAY_SIZING_FIXED((float)icon_d) }
                }
            }) {}

            CLAY(CLAY_ID("ModalTextColumn"), {
                .layout = {
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() }
                }
            }) {
                CLAY(CLAY_ID("ModalHeader"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED((float)hdr_h) }
                    }
                }) {}
                CLAY(CLAY_ID("ModalGapHdrBody"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(8) }
                    }
                }) {}
                CLAY(CLAY_ID("ModalBody"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED((float)body_h) }
                    }
                }) {}
            }
        }

        CLAY(CLAY_ID("ModalGapContentButtons"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(20) }
            }
        }) {}

        CLAY(CLAY_ID("ModalButtonRow"), {
            .layout = {
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED((float)btn_h) },
                .childAlignment = { .x = CLAY_ALIGN_X_RIGHT, .y = CLAY_ALIGN_Y_CENTER },
                .childGap = 10
            }
        }) {
            if (has_cancel) {
                CLAY(CLAY_ID("ModalBtnPrimary"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIXED((float)btn_w), CLAY_SIZING_FIXED((float)btn_h) }
                    }
                }) {}
                CLAY(CLAY_ID("ModalBtnCancel"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIXED((float)btn_w), CLAY_SIZING_FIXED((float)btn_h) }
                    }
                }) {}
            } else {
                CLAY(CLAY_ID("ModalBtnPrimary"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIXED((float)btn_w), CLAY_SIZING_FIXED((float)btn_h) }
                    }
                }) {}
            }
        }
    }

    Clay_EndLayout(0);

    Clay_ElementData badgeData = Clay_GetElementData(CLAY_ID("ModalBadge"));
    if (badgeData.found) {
        out_layout->rc_badge = (RECT){
            (int)badgeData.boundingBox.x,
            (int)badgeData.boundingBox.y,
            (int)(badgeData.boundingBox.x + badgeData.boundingBox.width),
            (int)(badgeData.boundingBox.y + badgeData.boundingBox.height)
        };
    } else {
        out_layout->rc_badge = (RECT){ icon_x, icon_y, icon_x + icon_d, icon_y + icon_d };
    }

    Clay_ElementData hdrData = Clay_GetElementData(CLAY_ID("ModalHeader"));
    if (hdrData.found) {
        out_layout->rc_header = (RECT){
            (int)hdrData.boundingBox.x,
            (int)hdrData.boundingBox.y,
            (int)(hdrData.boundingBox.x + hdrData.boundingBox.width),
            (int)(hdrData.boundingBox.y + hdrData.boundingBox.height)
        };
    } else {
        out_layout->rc_header = (RECT){ text_x, icon_y + 2, text_r, icon_y + 2 + hdr_h };
    }

    Clay_ElementData bodyData = Clay_GetElementData(CLAY_ID("ModalBody"));
    if (bodyData.found) {
        out_layout->rc_body = (RECT){
            (int)bodyData.boundingBox.x,
            (int)bodyData.boundingBox.y,
            (int)(bodyData.boundingBox.x + bodyData.boundingBox.width),
            (int)(bodyData.boundingBox.y + bodyData.boundingBox.height)
        };
    } else {
        int body_y = icon_y + hdr_h + 8;
        out_layout->rc_body = (RECT){ text_x, body_y, text_r, body_y + body_h };
    }

    Clay_ElementData btnPrimaryData = Clay_GetElementData(CLAY_ID("ModalBtnPrimary"));
    if (btnPrimaryData.found) {
        out_layout->rc_btn_primary = (RECT){
            (int)btnPrimaryData.boundingBox.x,
            (int)btnPrimaryData.boundingBox.y,
            (int)(btnPrimaryData.boundingBox.x + btnPrimaryData.boundingBox.width),
            (int)(btnPrimaryData.boundingBox.y + btnPrimaryData.boundingBox.height)
        };
    } else {
        int by = total_h - 20 - btn_h;
        int bx = width - 20 - btn_w;
        if (has_cancel) bx -= (btn_w + 10);
        out_layout->rc_btn_primary = (RECT){ bx, by, bx + btn_w, by + btn_h };
    }

    if (has_cancel) {
        Clay_ElementData btnCancelData = Clay_GetElementData(CLAY_ID("ModalBtnCancel"));
        if (btnCancelData.found) {
            out_layout->rc_btn_cancel = (RECT){
                (int)btnCancelData.boundingBox.x,
                (int)btnCancelData.boundingBox.y,
                (int)(btnCancelData.boundingBox.x + btnCancelData.boundingBox.width),
                (int)(btnCancelData.boundingBox.y + btnCancelData.boundingBox.height)
            };
        } else {
            int by = total_h - 20 - btn_h;
            int bx = width - 20 - btn_w;
            out_layout->rc_btn_cancel = (RECT){ bx, by, bx + btn_w, by + btn_h };
        }
    }

    out_layout->dialog_width = width;
    out_layout->dialog_height = total_h;
    return true;
}

/* ========================================================================= */
/* Declarative About Modal Layout via Clay (100% ZuPather Parity)            */
/* ========================================================================= */
bool zc_clay_layout_about(
    int width,
    int top_offset,
    ZCClayAboutLayout *out_layout
) {
    if (!out_layout) return false;
    memset(out_layout, 0, sizeof(*out_layout));
    if (width <= 0) width = 520;

    if (!s_clay_init_done) {
        init_embedded_fonts();
        Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(sizeof(s_clay_arena_mem), s_clay_arena_mem);
        Clay_Dimensions dim = { (float)width, 420.0f };
        Clay_ErrorHandler err = { clay_error_cb, NULL };
        Clay_Initialize(arena, dim, err);
        Clay_SetMeasureTextFunction(clay_measure_text_cb, NULL);
        s_clay_init_done = true;
    }

    Clay_SetLayoutDimensions((Clay_Dimensions){ (float)width, 460.0f });
    Clay_BeginLayout();

    CLAY(CLAY_ID("AboutRoot"), {
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
            .padding = { 18, 18, (uint16_t)(16 + top_offset), 16 },
            .childGap = 10
        }
    }) {
        /* Header identity: Icon (48x48) + Text Stack (Title 22px, Subtitle 18px, Version 18px) */
        CLAY(CLAY_ID("AboutHeaderRow"), {
            .layout = {
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(58) },
                .childGap = 12,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY(CLAY_ID("AboutIcon"), {
                .layout = { .sizing = { CLAY_SIZING_FIXED(48), CLAY_SIZING_FIXED(48) } }
            }) {}
            CLAY(CLAY_ID("AboutHeaderStack"), {
                .layout = {
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
                    .childGap = 1
                }
            }) {
                CLAY(CLAY_ID("AboutTitle"), {
                    .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(22) } }
                }) {}
                CLAY(CLAY_ID("AboutSubtitle"), {
                    .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(18) } }
                }) {}
                CLAY(CLAY_ID("AboutVersion"), {
                    .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(18) } }
                }) {}
            }
        }

        /* 2-Line Summary Description (34px) */
        CLAY(CLAY_ID("AboutDesc"), {
            .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(34) } }
        }) {}

        /* Software Information Card (Card with 7 rows, multi-line row 4 for Engine Expansion) */
        CLAY(CLAY_ID("AboutCardInfo"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
                .padding = { 12, 12, 34, 8 },
                .childGap = 2
            }
        }) {
            #define DECLARE_ABOUT_ROW(n) \
                CLAY(CLAY_ID("AboutInfoRow" #n), { \
                    .layout = { \
                        .layoutDirection = CLAY_LEFT_TO_RIGHT, \
                        .sizing = { CLAY_SIZING_GROW(), (n == 4) ? CLAY_SIZING_FIXED(76) : CLAY_SIZING_FIXED(19) }, \
                        .childGap = 4, \
                        .childAlignment = { .y = (n == 4) ? CLAY_ALIGN_Y_TOP : CLAY_ALIGN_Y_CENTER } \
                    } \
                }) { \
                    CLAY(CLAY_ID("AboutInfoLbl" #n), { \
                        .layout = { .sizing = { CLAY_SIZING_FIXED(116), (n == 4) ? CLAY_SIZING_FIXED(76) : CLAY_SIZING_FIXED(19) } } \
                    }) {} \
                    CLAY(CLAY_ID("AboutInfoVal" #n), { \
                        .layout = { .sizing = { CLAY_SIZING_GROW(), (n == 4) ? CLAY_SIZING_FIXED(76) : CLAY_SIZING_FIXED(19) } } \
                    }) {} \
                }

            DECLARE_ABOUT_ROW(0)
            DECLARE_ABOUT_ROW(1)
            DECLARE_ABOUT_ROW(2)
            DECLARE_ABOUT_ROW(3)
            DECLARE_ABOUT_ROW(4)
            DECLARE_ABOUT_ROW(5)
            DECLARE_ABOUT_ROW(6)

            #undef DECLARE_ABOUT_ROW
        }

        /* Bottom Action Buttons: Check for Updates + Coffee + GitHub + Close */
        CLAY(CLAY_ID("AboutBottomButtons"), {
            .layout = {
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(30) },
                .childGap = 8,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY(CLAY_ID("AboutBtnCheckUpdates"), {
                .layout = { .sizing = { CLAY_SIZING_FIXED(136), CLAY_SIZING_FIXED(30) } }
            }) {}
            CLAY(CLAY_ID("AboutBtnBuyCoffee"), {
                .layout = { .sizing = { CLAY_SIZING_FIXED(136), CLAY_SIZING_FIXED(30) } }
            }) {}
            CLAY(CLAY_ID("AboutBtnSpacer"), {
                .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(30) } }
            }) {}
            CLAY(CLAY_ID("AboutBtnGitHub"), {
                .layout = { .sizing = { CLAY_SIZING_FIXED(91), CLAY_SIZING_FIXED(30) } }
            }) {}
            CLAY(CLAY_ID("AboutBtnClose"), {
                .layout = { .sizing = { CLAY_SIZING_FIXED(91), CLAY_SIZING_FIXED(30) } }
            }) {}
        }
    }

    Clay_EndLayout(0);

    out_layout->rc_icon = zc_get_clay_rect(CLAY_ID("AboutIcon"));
    out_layout->rc_title = zc_get_clay_rect(CLAY_ID("AboutTitle"));
    out_layout->rc_subtitle = zc_get_clay_rect(CLAY_ID("AboutSubtitle"));
    out_layout->rc_version = zc_get_clay_rect(CLAY_ID("AboutVersion"));
    out_layout->rc_desc = zc_get_clay_rect(CLAY_ID("AboutDesc"));
    out_layout->rc_card_info = zc_get_clay_rect(CLAY_ID("AboutCardInfo"));

    #define GET_ABOUT_ROW(n) do { \
        out_layout->rc_info_row_lbl[n] = zc_get_clay_rect(CLAY_ID("AboutInfoLbl" #n)); \
        out_layout->rc_info_row_val[n] = zc_get_clay_rect(CLAY_ID("AboutInfoVal" #n)); \
    } while(0)

    GET_ABOUT_ROW(0);
    GET_ABOUT_ROW(1);
    GET_ABOUT_ROW(2);
    GET_ABOUT_ROW(3);
    GET_ABOUT_ROW(4);
    GET_ABOUT_ROW(5);
    GET_ABOUT_ROW(6);

    #undef GET_ABOUT_ROW

    out_layout->rc_btn_check_updates = zc_get_clay_rect(CLAY_ID("AboutBtnCheckUpdates"));
    out_layout->rc_btn_buy_coffee = zc_get_clay_rect(CLAY_ID("AboutBtnBuyCoffee"));
    out_layout->rc_btn_github = zc_get_clay_rect(CLAY_ID("AboutBtnGitHub"));
    out_layout->rc_btn_close = zc_get_clay_rect(CLAY_ID("AboutBtnClose"));

    out_layout->dialog_width = width;
    out_layout->dialog_height = out_layout->rc_btn_close.bottom + 16;
    return true;
}

/* ========================================================================= */
/* Declarative Keyboard Shortcuts Modal Layout via Clay                      */
/* ========================================================================= */
bool zc_clay_layout_shortcuts(
    int width,
    int top_offset,
    const int card_row_counts[3],
    int uniform_badge_w,
    ZCClayShortcutsLayout *out_layout
) {
    if (!out_layout) return false;
    memset(out_layout, 0, sizeof(*out_layout));
    if (width <= 0) width = 540;
    if (top_offset < 0) top_offset = 0;

    float uniform_bw = (uniform_badge_w > 110) ? (float)uniform_badge_w : 110.0f;

    if (!s_clay_init_done) {
        init_embedded_fonts();
        Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(sizeof(s_clay_arena_mem), s_clay_arena_mem);
        Clay_Dimensions dim = { (float)width, 700.0f };
        Clay_ErrorHandler err = { clay_error_cb, NULL };
        Clay_Initialize(arena, dim, err);
        Clay_SetMeasureTextFunction(clay_measure_text_cb, NULL);
        s_clay_init_done = true;
    }
    Clay_SetLayoutDimensions((Clay_Dimensions){ (float)width, 700.0f });

    Clay_BeginLayout();

    CLAY(CLAY_ID("ShortcutsRoot"), {
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
            .padding = { 18, 18, (uint16_t)(16 + top_offset), 16 },
            .childGap = 10
        }
    }) {
        /* Header identity: Title (22px) + Subtitle (16px) */
        CLAY(CLAY_ID("ShortcutsHeader"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(40) },
                .childGap = 2
            }
        }) {
            CLAY(CLAY_ID("ShortcutsTitle"), {
                .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(22) } }
            }) {}
            CLAY(CLAY_ID("ShortcutsSubtitle"), {
                .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(16) } }
            }) {}
        }

        /* Body container: 3 Stacked Cards */
        CLAY(CLAY_ID("ShortcutsBody"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
                .childGap = 10
            }
        }) {
            for (int c = 0; c < 3; ++c) {
                CLAY(CLAY_IDI("ShortcutsCard", c), {
                    .layout = {
                        .layoutDirection = CLAY_TOP_TO_BOTTOM,
                        .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
                        .padding = { 10, 10, 8, 8 },
                        .childGap = 1
                    }
                }) {
                    CLAY(CLAY_IDI("ShortcutsCardHdr", c), {
                        .layout = {
                            .layoutDirection = CLAY_LEFT_TO_RIGHT,
                            .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(20) },
                            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                        }
                    }) {
                        CLAY(CLAY_IDI("ShortcutsCardTitle", c), {
                            .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(18) } }
                        }) {}
                    }

                    CLAY(CLAY_IDI("ShortcutsCardSep", c), {
                        .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(1) } }
                    }) {}

                    CLAY(CLAY_IDI("ShortcutsCardBody", c), {
                        .layout = {
                            .layoutDirection = CLAY_TOP_TO_BOTTOM,
                            .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIT() },
                            .childGap = 1
                        }
                    }) {
                        int cnt = card_row_counts ? card_row_counts[c] : 0;
                        if (cnt > 10) cnt = 10;
                        for (int r = 0; r < cnt; ++r) {
                            int key_idx = c * 10 + r;
                            CLAY(CLAY_IDI("ShortcutsRowBg", key_idx), {
                                .layout = {
                                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                                    .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(22) },
                                    .padding = { 6, 6, 1, 1 },
                                    .childGap = 8,
                                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                                }
                            }) {
                                CLAY(CLAY_IDI("ShortcutsRowLbl", key_idx), {
                                    .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(18) } }
                                }) {}
                                CLAY(CLAY_IDI("ShortcutsRowBadge", key_idx), {
                                    .layout = { .sizing = { CLAY_SIZING_FIXED(uniform_bw), CLAY_SIZING_FIXED(18) } }
                                }) {}
                            }
                        }
                    }
                }
            }
        }

        /* Footer Bar */
        CLAY(CLAY_ID("ShortcutsFooterBar"), {
            .layout = {
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(28) },
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
                .childGap = 12
            }
        }) {
            CLAY(CLAY_ID("ShortcutsFooterHint"), {
                .layout = { .sizing = { CLAY_SIZING_GROW(), CLAY_SIZING_FIXED(20) } }
            }) {}
            CLAY(CLAY_ID("ShortcutsBtnClose"), {
                .layout = { .sizing = { CLAY_SIZING_FIXED(96), CLAY_SIZING_FIXED(28) } }
            }) {}
        }
    }

    Clay_EndLayout(0);

    out_layout->rc_header = zc_get_clay_rect(CLAY_ID("ShortcutsHeader"));
    out_layout->rc_title = zc_get_clay_rect(CLAY_ID("ShortcutsTitle"));
    out_layout->rc_subtitle = zc_get_clay_rect(CLAY_ID("ShortcutsSubtitle"));

    for (int c = 0; c < 3; ++c) {
        out_layout->rc_card[c] = zc_get_clay_rect(CLAY_IDI("ShortcutsCard", c));
        out_layout->rc_card_hdr[c] = zc_get_clay_rect(CLAY_IDI("ShortcutsCardHdr", c));
        out_layout->rc_card_title[c] = zc_get_clay_rect(CLAY_IDI("ShortcutsCardTitle", c));
        out_layout->rc_card_sep[c] = zc_get_clay_rect(CLAY_IDI("ShortcutsCardSep", c));
        out_layout->rc_card_body[c] = zc_get_clay_rect(CLAY_IDI("ShortcutsCardBody", c));

        int cnt = card_row_counts ? card_row_counts[c] : 0;
        if (cnt > 10) cnt = 10;
        for (int r = 0; r < cnt; ++r) {
            int key_idx = c * 10 + r;
            out_layout->rc_row_bg[c][r] = zc_get_clay_rect(CLAY_IDI("ShortcutsRowBg", key_idx));
            out_layout->rc_row_lbl[c][r] = zc_get_clay_rect(CLAY_IDI("ShortcutsRowLbl", key_idx));
            out_layout->rc_row_badge[c][r] = zc_get_clay_rect(CLAY_IDI("ShortcutsRowBadge", key_idx));
        }
    }

    out_layout->rc_footer_bar = zc_get_clay_rect(CLAY_ID("ShortcutsFooterBar"));
    out_layout->rc_footer_hint = zc_get_clay_rect(CLAY_ID("ShortcutsFooterHint"));
    out_layout->rc_btn_close = zc_get_clay_rect(CLAY_ID("ShortcutsBtnClose"));
    out_layout->dialog_width = width;
    out_layout->dialog_height = out_layout->rc_footer_bar.bottom + 16;
    return true;
}
