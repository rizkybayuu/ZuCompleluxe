package com.rizkybayuu.zucompleluxe;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.PendingIntent;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Insets;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.text.InputType;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowInsets;
import android.widget.EditText;
import android.widget.FrameLayout;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

public class PatcherActivity extends Activity implements SurfaceHolder.Callback {
    private static final int REQ_OPEN_DOC_TREE = 1001;

    private SurfaceView surfaceView;
    private volatile boolean surfaceAlive = false;
    private Thread renderThread;
    private float screenDensity = 2.5f;
    private File unpackedAssetsDir;
    private volatile String lastInstalledAppName = ApkBuilderSigner.DEFAULT_APP_NAME;
    private volatile String lastInstalledPkgName = ApkBuilderSigner.BASE_PACKAGE_NAME;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        screenDensity = getResources().getDisplayMetrics().density;
        unpackedAssetsDir = new File(getFilesDir(), "zc_assets");

        File appDir = getExternalFilesDir(null);
        if (appDir == null) appDir = getFilesDir();
        appDir.mkdirs();
        String appDirPath = appDir.getAbsolutePath();
        PatcherNative.nativeInitApp(this, appDirPath, appDirPath);
        bakeAndUploadFontAtlas();
        syncPermissionsToNative();

        final FrameLayout rootContainer = new FrameLayout(this);
        rootContainer.setBackgroundColor(0xFF16181C);
        surfaceView = new SurfaceView(this);
        surfaceView.getHolder().addCallback(this);
        surfaceView.setOnTouchListener(new View.OnTouchListener() {
            @Override
            public boolean onTouch(View v, MotionEvent event) {
                int act = event.getActionMasked();
                int nativeAct;
                switch (act) {
                    case MotionEvent.ACTION_DOWN:   nativeAct = 0; break;
                    case MotionEvent.ACTION_UP:     nativeAct = 1; break;
                    case MotionEvent.ACTION_MOVE:   nativeAct = 2; break;
                    case MotionEvent.ACTION_CANCEL: nativeAct = 3; break;
                    default: return true;
                }
                PatcherNative.nativeOnTouch(nativeAct, event.getX(), event.getY());
                return true;
            }
        });
        surfaceView.setOnGenericMotionListener(new View.OnGenericMotionListener() {
            @Override
            public boolean onGenericMotion(View v, MotionEvent event) {
                if (event.getAction() == MotionEvent.ACTION_SCROLL) {
                    PatcherNative.nativeOnScroll(
                            event.getX(), event.getY(),
                            event.getAxisValue(MotionEvent.AXIS_HSCROLL),
                            event.getAxisValue(MotionEvent.AXIS_VSCROLL));
                    return true;
                }
                return false;
            }
        });
        rootContainer.addView(surfaceView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));
        rootContainer.setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener() {
            @Override
            public WindowInsets onApplyWindowInsets(View v, WindowInsets insets) {
                if (Build.VERSION.SDK_INT >= 30) {
                    Insets sys = insets.getInsets(
                            WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                    v.setPadding(sys.left, sys.top, sys.right, sys.bottom);
                } else {
                    v.setPadding(
                            insets.getSystemWindowInsetLeft(),
                            insets.getSystemWindowInsetTop(),
                            insets.getSystemWindowInsetRight(),
                            insets.getSystemWindowInsetBottom());
                }
                return insets;
            }
        });
        setContentView(rootContainer);
        rootContainer.requestApplyInsets();
        handleInstallerIntent(getIntent());
    }

    @Override
    protected void onResume() {
        super.onResume();
        syncPermissionsToNative();
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        handleInstallerIntent(intent);
    }

    @Override
    public void onBackPressed() {
        if (!PatcherNative.nativeOnBackPressed()) {
            super.onBackPressed();
        }
    }

    private void syncPermissionsToNative() {
        boolean allFiles = (Build.VERSION.SDK_INT < 30) || Environment.isExternalStorageManager();
        boolean canInstall = (Build.VERSION.SDK_INT < 26) || getPackageManager().canRequestPackageInstalls();
        PatcherNative.nativeSetPermissions(allFiles, canInstall);
    }

    private void handleInstallerIntent(Intent intent) {
        if (intent == null) return;
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, Integer.MIN_VALUE);
        if (status == Integer.MIN_VALUE) return;

        String msg = intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE);
        String label = (lastInstalledAppName != null && !lastInstalledAppName.isEmpty())
                ? lastInstalledAppName
                : ApkBuilderSigner.DEFAULT_APP_NAME;
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent confirmIntent = intent.getParcelableExtra(Intent.EXTRA_INTENT);
            if (confirmIntent != null) {
                PatcherNative.nativeLog("[APK] Requesting installation confirmation for \"" + label + "\"...");
                startActivity(confirmIntent);
            } else {
                PatcherNative.nativeLog("[ERROR] PackageInstaller pending confirmation had null EXTRA_INTENT.");
                PatcherNative.nativeFinishBusy(3, "Installer intent missing");
            }
        } else if (status == PackageInstaller.STATUS_SUCCESS) {
            PatcherNative.nativeLog("[SUCCESS] \"" + label + "\" APK (" + lastInstalledPkgName + ") installed cleanly!");
            PatcherNative.nativeFinishBusy(1, label + " APK installed - Ready to launch");
        } else if (status == PackageInstaller.STATUS_FAILURE_ABORTED) {
            PatcherNative.nativeLog("[WARN] \"" + label + "\" APK installation cancelled by user.");
            PatcherNative.nativeFinishBusy(2, "PE patched (APK install cancelled)");
        } else {
            String err = "[ERROR] PackageInstaller failed (status=" + status + "): "
                    + (msg != null ? msg : "unknown error");
            PatcherNative.nativeLog(err);
            PatcherNative.nativeFinishBusy(3, "APK install failed");
        }
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        final Surface surf = holder.getSurface();
        surfaceAlive = true;
        renderThread = new Thread(new Runnable() {
            @Override
            public void run() {
                PatcherNative.nativeSurfaceCreated(surf);
                long prev = System.nanoTime();
                try {
                    while (surfaceAlive) {
                        long now = System.nanoTime();
                        float dt = (now - prev) / 1_000_000_000.0f;
                        prev = now;
                        PatcherNative.nativeRenderFrame(dt);
                        try {
                            Thread.sleep(16);
                        } catch (InterruptedException ignored) {
                            break;
                        }
                    }
                } finally {
                    PatcherNative.nativeSurfaceDestroyed();
                }
            }
        }, "ClayRenderThread");
        renderThread.start();
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        PatcherNative.nativeSurfaceChanged(width, height, screenDensity);
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        surfaceAlive = false;
        if (renderThread != null) {
            renderThread.interrupt();
            try {
                renderThread.join(1500);
            } catch (InterruptedException ignored) {}
            renderThread = null;
        }
    }

    private void bakeAndUploadFontAtlas() {
        final String[] assetPaths = {
            "fonts/AtkinsonHyperlegible-Regular.ttf",
            "fonts/AtkinsonHyperlegible-Bold.ttf",
            "fonts/JetBrainsMono-Regular.ttf",
            "fonts/JetBrainsMono-Bold.ttf"
        };
        final int FONT_COUNT = 4;
        final int FIRST_CH = 32;
        final int CHAR_CNT = 95;
        final int ATLAS_W = 1024;
        final int ATLAS_H = 1024;
        final float BASE_PX = 34.0f;

        float[] advances = new float[FONT_COUNT * CHAR_CNT];
        float[] u0 = new float[FONT_COUNT * CHAR_CNT];
        float[] v0 = new float[FONT_COUNT * CHAR_CNT];
        float[] u1 = new float[FONT_COUNT * CHAR_CNT];
        float[] v1 = new float[FONT_COUNT * CHAR_CNT];
        float[] gw = new float[FONT_COUNT * CHAR_CNT];
        float[] gh = new float[FONT_COUNT * CHAR_CNT];
        float[] ascents = new float[FONT_COUNT];
        float[] lineHs = new float[FONT_COUNT];

        Bitmap bmp = Bitmap.createBitmap(ATLAS_W, ATLAS_H, Bitmap.Config.ARGB_8888);
        bmp.eraseColor(Color.TRANSPARENT);
        Canvas canvas = new Canvas(bmp);
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
        paint.setColor(Color.WHITE);
        paint.setTextSize(BASE_PX);

        int penX = 2;
        int penY = 2;
        int rowH = 0;

        for (int f = 0; f < FONT_COUNT; f++) {
            Typeface tf;
            try {
                tf = Typeface.createFromAsset(getAssets(), assetPaths[f]);
            } catch (Exception e) {
                tf = (f >= 2) ? Typeface.MONOSPACE : Typeface.SANS_SERIF;
            }
            paint.setTypeface(tf);
            Paint.FontMetrics fm = paint.getFontMetrics();
            float asc = -fm.ascent;
            float lh = (fm.descent - fm.ascent) + 2.0f;
            ascents[f] = asc;
            lineHs[f] = lh;
            int cellH = (int) Math.ceil(lh) + 2;

            for (int c = 0; c < CHAR_CNT; c++) {
                String ch = String.valueOf((char) (FIRST_CH + c));
                float adv = paint.measureText(ch);
                int cellW = Math.max(4, (int) Math.ceil(adv) + 4);
                if (penX + cellW + 2 >= ATLAS_W) {
                    penX = 2;
                    penY += rowH + 2;
                    rowH = 0;
                }
                if (cellH > rowH) rowH = cellH;

                canvas.drawText(ch, penX + 1.0f, penY + asc, paint);

                int idx = f * CHAR_CNT + c;
                advances[idx] = adv;
                gw[idx] = adv + 2.0f;
                gh[idx] = lh;
                u0[idx] = (float) (penX + 1) / (float) ATLAS_W;
                v0[idx] = (float) penY / (float) ATLAS_H;
                u1[idx] = (float) (penX + 1 + adv + 2.0f) / (float) ATLAS_W;
                v1[idx] = (float) (penY + lh) / (float) ATLAS_H;

                penX += cellW + 2;
            }
        }

        int[] argb = new int[ATLAS_W * ATLAS_H];
        bmp.getPixels(argb, 0, ATLAS_W, 0, 0, ATLAS_W, ATLAS_H);
        bmp.recycle();

        byte[] alpha = new byte[ATLAS_W * ATLAS_H];
        for (int i = 0; i < argb.length; i++) {
            alpha[i] = (byte) ((argb[i] >>> 24) & 0xFF);
        }

        PatcherNative.nativeUploadFontAtlas(
                ATLAS_W, ATLAS_H, BASE_PX,
                advances, u0, v0, u1, v1, gw, gh, ascents, lineHs, alpha);
    }

    private void unpackAssetsTree(String assetSubdir, File dstDir) {
        try {
            String[] entries = getAssets().list(assetSubdir);
            if (entries == null || entries.length == 0) {
                File outFile = dstDir;
                if (outFile.exists() && outFile.length() > 0) return;
                if (outFile.getParentFile() != null) outFile.getParentFile().mkdirs();
                try (InputStream in = getAssets().open(assetSubdir);
                     FileOutputStream out = new FileOutputStream(outFile)) {
                    byte[] buf = new byte[16384];
                    int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                }
                return;
            }
            dstDir.mkdirs();
            for (String e : entries) {
                unpackAssetsTree(assetSubdir + "/" + e, new File(dstDir, e));
            }
        } catch (Exception ignored) {}
    }

    /* Native C UI -> Android Activity callbacks */

    @SuppressWarnings("unused")
    public void onNativeRequestPermissions() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (Build.VERSION.SDK_INT >= 30 && !Environment.isExternalStorageManager()) {
                    try {
                        startActivity(new Intent(
                                Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                                Uri.parse("package:" + getPackageName())));
                        return;
                    } catch (Exception e) {
                        PatcherNative.nativeLog("[ERROR] Failed to open All Files Access settings: " + e.getMessage());
                    }
                }
                if (Build.VERSION.SDK_INT >= 26 && !getPackageManager().canRequestPackageInstalls()) {
                    try {
                        startActivity(new Intent(
                                Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                                Uri.parse("package:" + getPackageName())));
                    } catch (Exception e) {
                        PatcherNative.nativeLog("[ERROR] Failed to open Install Unknown Apps settings: " + e.getMessage());
                    }
                }
            }
        });
    }

    @SuppressWarnings("unused")
    public void onNativeBrowseFolder() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
                    startActivityForResult(i, REQ_OPEN_DOC_TREE);
                } catch (Exception e) {
                    PatcherNative.nativeLog("[ERROR] Folder picker unavailable: " + e.getMessage());
                }
            }
        });
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_OPEN_DOC_TREE && resultCode == RESULT_OK && data != null) {
            Uri uri = data.getData();
            if (uri != null) {
                String docId = DocumentsContract.getTreeDocumentId(uri);
                String resolved = resolveTreeDocPath(docId);
                if (resolved != null) {
                    PatcherNative.nativeSetFolder(resolved);
                } else {
                    PatcherNative.nativeLog("[WARN] Unsupported storage volume (" + docId
                            + "). Enter a local /storage/emulated/0/... path.");
                }
            }
        }
    }

    private static String resolveTreeDocPath(String docId) {
        if (docId == null) return null;
        if (docId.startsWith("primary:")) {
            return "/storage/emulated/0/" + docId.substring("primary:".length());
        }
        if ("primary".equals(docId)) {
            return "/storage/emulated/0";
        }
        int colon = docId.indexOf(':');
        if (colon > 0) {
            String vol = docId.substring(0, colon);
            String rel = docId.substring(colon + 1);
            File cand = new File("/storage/" + vol + "/" + rel);
            if (cand.exists()) return cand.getAbsolutePath();
        }
        return null;
    }

    @SuppressWarnings("unused")
    public void onNativeRequestTextEdit(final int targetId, final String title,
                                        final String initialVal, final boolean numericOnly) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                final EditText et = new EditText(PatcherActivity.this);
                et.setText(initialVal != null ? initialVal : "");
                if (numericOnly) {
                    et.setInputType(InputType.TYPE_CLASS_NUMBER);
                }
                et.setSelection(et.getText().length());
                new AlertDialog.Builder(PatcherActivity.this)
                        .setTitle(title)
                        .setView(et)
                        .setPositiveButton("Apply", new DialogInterface.OnClickListener() {
                            @Override
                            public void onClick(DialogInterface dialog, int which) {
                                PatcherNative.nativeApplyTextEdit(targetId, et.getText().toString().trim());
                            }
                        })
                        .setNegativeButton("Cancel", null)
                        .show();
            }
        });
    }

    private void ensureAssetsUnpacked(boolean needFullGame) {
        File modDir = new File(unpackedAssetsDir, "modules");
        File modStamp = new File(modDir, ".unpacked_modules_v08");
        if (!modStamp.exists()) {
            PatcherNative.nativeLog("[ASSETS] Unpacking sidecar DLL modules...");
            unpackAssetsTree("modules", modDir);
            try { modStamp.createNewFile(); } catch (Exception ignored) {}
        }
        File poDir = new File(unpackedAssetsDir, "patch-only");
        File poStamp = new File(poDir, ".unpacked_v08");
        if (!poStamp.exists()) {
            PatcherNative.nativeLog("[ASSETS] Unpacking patch-only definitions...");
            unpackAssetsTree("patch-only", poDir);
            try { poStamp.createNewFile(); } catch (Exception ignored) {}
        }
        if (needFullGame) {
            File fgDir = new File(unpackedAssetsDir, "full-game");
            File fgStamp = new File(fgDir, ".unpacked_v08");
            if (!fgStamp.exists()) {
                PatcherNative.nativeLog("[ASSETS] Unpacking Full-Game assets (first-time setup)...");
                unpackAssetsTree("full-game", fgDir);
                try { fgStamp.createNewFile(); } catch (Exception ignored) {}
            }
        }
    }

    @SuppressWarnings("unused")
    public void onNativeStartPatch() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                syncPermissionsToNative();
                if (Build.VERSION.SDK_INT >= 30 && !Environment.isExternalStorageManager()) {
                    PatcherNative.nativeLog("[WARN] Grant All Files Access before patching.");
                    onNativeRequestPermissions();
                    return;
                }
                if (Build.VERSION.SDK_INT >= 26 && !getPackageManager().canRequestPackageInstalls()) {
                    PatcherNative.nativeLog("[WARN] Allow 'Install unknown apps' for ZuCompleluxe, then tap Patch again.");
                    onNativeRequestPermissions();
                    return;
                }

                final boolean needFullGame = PatcherNative.nativeIsFullGameMode();
                final String rawAppName = PatcherNative.nativeGetAppName();
                final String appName = ApkBuilderSigner.normalizeAppName(rawAppName);
                final String pkgName = ApkBuilderSigner.derivePackageName(appName);
                lastInstalledAppName = appName;
                lastInstalledPkgName = pkgName;
                new Thread(new Runnable() {
                    @Override
                    public void run() {
                        try {
                            ensureAssetsUnpacked(needFullGame);
                            File iconOut = new File(getCacheDir(), "zuma_extracted_icon.png");
                            String cfg = PatcherNative.nativeRunPePatchAndExtractIcon(
                                    unpackedAssetsDir.getAbsolutePath(),
                                    iconOut.getAbsolutePath());
                            if (cfg == null) {
                                return;
                            }

                            PatcherNative.nativeLog("[APK] Building & signing \"" + appName
                                    + "\" (pkg=" + pkgName + ", Adaptive icon + APK v2)...");
                            File outApk = new File(getCacheDir(), "runner_" + pkgName + ".apk");
                            File keyDir = new File(getFilesDir(), "local_signer");
                            keyDir.mkdirs();

                            try (InputStream tplIn = getAssets().open("runner_template.apk")) {
                                ApkBuilderSigner.buildAndSign(tplIn, iconOut, cfg, appName, pkgName, keyDir, outApk);
                            }
                            PatcherNative.nativeLog("[APK] Built \"" + appName + "\" (" + outApk.length()
                                    + " bytes). Committing PackageInstaller session...");

                            commitApkInstallSession(outApk);
                        } catch (Exception e) {
                            PatcherNative.nativeLog("[ERROR] APK packaging/install error: " + e.toString());
                            PatcherNative.nativeFinishBusy(3, "APK build error");
                        }
                    }
                }, "ZcPatchWorker").start();
            }
        });
    }

    private void commitApkInstallSession(File apkFile) throws Exception {
        PackageInstaller pi = getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(
                PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        int sessionId = pi.createSession(params);
        try (PackageInstaller.Session session = pi.openSession(sessionId)) {
            try (InputStream in = new FileInputStream(apkFile);
                 OutputStream out = session.openWrite("ZumaRunner.apk", 0, apkFile.length())) {
                byte[] buf = new byte[16384];
                int n;
                while ((n = in.read(buf)) > 0) {
                    out.write(buf, 0, n);
                }
                session.fsync(out);
            }
            Intent callbackIntent = new Intent(this, PatcherActivity.class);
            callbackIntent.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
            PendingIntent piStatus = PendingIntent.getActivity(
                    this, sessionId, callbackIntent,
                    Build.VERSION.SDK_INT >= 31
                            ? (PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE)
                            : PendingIntent.FLAG_UPDATE_CURRENT);
            session.commit(piStatus.getIntentSender());
        }
    }

    @SuppressWarnings("unused")
    public void onNativeStartRestore() {
        if (Build.VERSION.SDK_INT >= 30 && !Environment.isExternalStorageManager()) {
            PatcherNative.nativeLog("[WARN] Grant All Files Access before restoring.");
            onNativeRequestPermissions();
            return;
        }
        new Thread(new Runnable() {
            @Override
            public void run() {
                PatcherNative.nativeRunRestore();
            }
        }, "ZcRestoreWorker").start();
    }

    @SuppressWarnings("unused")
    public void onNativeLaunchGame() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                String appName = ApkBuilderSigner.normalizeAppName(PatcherNative.nativeGetAppName());
                String pkgName = ApkBuilderSigner.derivePackageName(appName);
                try {
                    Intent launch = getPackageManager().getLaunchIntentForPackage(pkgName);
                    if (launch == null) {
                        launch = new Intent(Intent.ACTION_MAIN);
                        launch.addCategory(Intent.CATEGORY_LAUNCHER);
                        launch.setClassName(pkgName, "com.rizkybayuu.zumadeluxe.ZumaRunnerActivity");
                    }
                    launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                    PatcherNative.nativeLog("[LAUNCH] Launching \"" + appName + "\" (" + pkgName + ")...");
                    startActivity(launch);
                } catch (Exception e) {
                    PatcherNative.nativeLog("[WARN] \"" + appName + "\" APK (" + pkgName
                            + ") is not installed yet. Tap \"Patch Zuma Deluxe\" first.");
                }
            }
        });
    }

    @SuppressWarnings("unused")
    public void onNativeOpenUrl(final String url) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
                } catch (Exception e) {
                    PatcherNative.nativeLog("[WARN] Could not open browser: " + e.getMessage());
                }
            }
        });
    }

    @SuppressWarnings("unused")
    public void onNativeExitApp() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                finish();
            }
        });
    }
}
