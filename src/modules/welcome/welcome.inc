/* ======================= v2.9.3: first-run guide =======================
   Included once by minidock.c right before WinMain.  A Mica window (light / dark like the settings window): a few intro pages, the GitHub address,
   then the choice of how to use MiniDock (dock only / dock + status bar).  It can be skipped at any time; Settings > About opens it again. */
#define CLS_WELCOME L"MiniDockWelcome"
enum { WL_INTRO0, WL_INTRO1, WL_INTRO2, WL_INTRO3, WL_INTRO4, WL_MODE, WL_WIDGETS, WL_NPAGE };
enum { WH_SKIP = 1, WH_PREV, WH_NEXT, WH_GH, WH_MODE1, WH_MODE2, WH_DONE, WH_TILE0 = 100 };
static HWND g_hwel;
static int g_wlPage, g_wlHover = -1;
static HDC g_wlDc; static HBITMAP g_wlBmp, g_wlOld; static BYTE *g_wlBits; static int g_wlW, g_wlH; static BOOL g_wlMica;
static struct { RECT r; int id; } g_wlHit[48]; static int g_wlNHit;
static signed char g_wlTog[24];   /* widget choices for the dock-only mode */
static const DcTile *g_wlTile[24]; static int g_wlNTile;
static GpStringFormat *g_wlFmt;

static void WlCollectTiles(void) {
    g_wlNTile = 0;
    for (int grp = 0; grp < 4; grp++) {
        const DcTile *t; int n = DcGroup(grp, &t);
        for (int i = 0; i < n && g_wlNTile < 24; i++) {
            if (!t[i].dock || t[i].dock == &cfg.notes) continue;
            g_wlTile[g_wlNTile] = &t[i]; g_wlTog[g_wlNTile] = (t[i].dock==&cfg.clock || t[i].dock==&cfg.notifyW || t[i].dock==&cfg.ctrlCenter || t[i].dock==&cfg.battW); g_wlNTile++;
        }
    }
}
static void WlHit(int id, float x, float y, float w, float h) {
    if (g_wlNHit >= 48) return;
    g_wlHit[g_wlNHit].id = id;
    SetRect(&g_wlHit[g_wlNHit].r, (int)x, (int)y, (int)(x + w), (int)(y + h)); g_wlNHit++;
}
static void WlText(GpGraphics *g, const WCHAR *t, GpFont *f, float x, float y, float w, float h, ARGB c, int align) {   /* wrapped text */
    if (!g_wlFmt) GdipCreateStringFormat(0, 0, &g_wlFmt);
    if (!g_wlFmt) return;
    GdipSetStringFormatAlign(g_wlFmt, align);
    GdipSetStringFormatLineAlign(g_wlFmt, 0);
    GpBrush *b = NULL; GdipCreateSolidFill(c, &b);
    RectF rc = { x, y, w, h };
    if (b) { GdipDrawString(g, t, -1, f, &rc, g_wlFmt, b); GdipDeleteBrush(b); }
}
static void WlBtn(GpGraphics *g, int id, const WCHAR *t, float x, float y, float w, float h, BOOL primary) {
    BOOL hv = g_wlHover == id;
    if (primary) FillRR(g, hv ? WithA(UiAccent(), 0.88f) : UiAccent(), x, y, w, h, (float)Sc(8));
    else { FillRR(g, hv ? WithA(cHover, 1.f) : CtrlFill(), x, y, w, h, (float)Sc(8)); StrokeRR(g, cLine, 1, x, y, w, h, (float)Sc(8)); }
    DrawCentered(g, t, g_font, x, y, w, h, primary ? UiOnAccent() : cText);
    WlHit(id, x, y, w, h);
}
static void WlCard(GpGraphics *g, float x, float y, float w, float h) { FillRR(g, cCard, x, y, w, h, (float)Sc(12)); StrokeRR(g, cLine, 1, x, y, w, h, (float)Sc(12)); }

/* a tiny picture of the desktop: dock at the bottom, optional status bar on top, optional widgets next to the dock */
static void WlSketch(GpGraphics *g, float x, float y, float w, float h, BOOL statusBar, BOOL widgets) {
    ARGB ac = UiAccent();
    FillRR(g, g_uiDark ? ARGBC(255, 24, 36, 58) : ARGBC(255, 205, 224, 248), x, y, w, h, (float)Sc(10));
    FillRR(g, WithA(ac, 0.30f), x + w * 0.10f, y + h * 0.18f, w * 0.40f, h * 0.46f, (float)Sc(8));   /* a window */
    FillRR(g, WithA(ac, 0.18f), x + w * 0.42f, y + h * 0.28f, w * 0.40f, h * 0.38f, (float)Sc(8));
    if (statusBar) {
        FillRR(g, g_uiDark ? ARGBC(190, 20, 22, 28) : ARGBC(200, 255, 255, 255), x + w * 0.03f, y + h * 0.04f, w * 0.94f, h * 0.10f, (float)Sc(5));
        FillRR(g, WithA(cText, 0.55f), x + w * 0.06f, y + h * 0.075f, w * 0.10f, h * 0.03f, 2.f);
        for (int i = 0; i < 6; i++) FillRR(g, WithA(cText, 0.55f), x + w * (0.93f - 0.045f * (i + 1)), y + h * 0.072f, w * 0.03f, h * 0.036f, 2.f);
    }
    float dw = w * (widgets ? 0.50f : 0.56f), dh = h * 0.15f, dx = x + (w - dw - (widgets ? w * 0.20f : 0.f)) / 2, dy = y + h - dh - h * 0.06f;
    FillRR(g, g_uiDark ? ARGBC(205, 40, 44, 54) : ARGBC(215, 255, 255, 255), dx, dy, dw, dh, dh * 0.34f);
    static const ARGB ic[6] = { 0xFF0A84FF, 0xFFFF9F0A, 0xFF30D158, 0xFFBF5AF2, 0xFFFF453A, 0xFF64D2FF };
    for (int i = 0; i < 6; i++) FillRR(g, ic[i], dx + dw * 0.05f + i * dw * 0.155f, dy + dh * 0.16f, dh * 0.68f, dh * 0.68f, dh * 0.18f);
    if (widgets) {
        float ww = w * 0.17f, wx = dx + dw + w * 0.02f;
        FillRR(g, g_uiDark ? ARGBC(205, 40, 44, 54) : ARGBC(215, 255, 255, 255), wx, dy, ww, dh, dh * 0.34f);
        FillRR(g, WithA(cText, 0.6f), wx + ww * 0.14f, dy + dh * 0.38f, ww * 0.30f, dh * 0.24f, 2.f);
        FillRR(g, WithA(cText, 0.6f), wx + ww * 0.56f, dy + dh * 0.38f, ww * 0.30f, dh * 0.24f, 2.f);
    }
}

static void WlPaint(HDC dc, int W, int H) {
    g_micaPaint = g_wlMica;
    UiColors();
    GpGraphics *g = NULL; GpBitmap *mb = NULL;
    if (g_wlMica) { if (GdipCreateBitmapFromScan0(W, H, W * 4, PXF_PARGB, g_wlBits, &mb) == 0) GdipGetImageGraphicsContext(mb, &g); }
    else GdipCreateFromHDC(dc, &g);
    if (!g) { if (mb) GdipDisposeImage(mb); return; }
    SetupG(g);
    GdipSetSmoothingMode(g, 5);
    if (g_wlMica) GdipGraphicsClear(g, 0); else GdipGraphicsClear(g, cBg);
    g_wlNHit = 0;
    float pad = (float)Sc(40), cw = W - 2 * pad, top = (float)Sc(34);
    int pg = g_wlPage;
    ARGB ac = UiAccent();
    static const WCHAR *const introTitle[5] = { L"欢迎使用 MiniDock", L"外观与位置，在这里设置", L"动效与小组件，在这里设置", L"维护与高级功能", L"遇到问题，欢迎反馈" };
    if (pg <= WL_INTRO4) DrawTextBox(g, introTitle[pg], g_fontTitle, pad, top, cw, (float)Sc(44), cText, TRUE);
    else if (pg == WL_MODE) DrawTextBox(g, L"选择一种使用方式", g_fontTitle, pad, top, cw, (float)Sc(44), cText, TRUE);
    else DrawTextBox(g, L"选择要显示的小组件", g_fontTitle, pad, top, cw, (float)Sc(44), cText, TRUE);

    float cy = top + Sc(64);
    if (pg == WL_INTRO0) {
        WlText(g, L"MiniDock 是一款为 Windows 打造的 Dock 栏：把常用的应用、系统状态和小工具收在屏幕边缘，用的时候伸手就到，不用的时候安静地待着。", g_font, pad, cy, cw, (float)Sc(60), cSub, 0);
        cy += Sc(74);
        static const WCHAR *const ft[4] = { L"极强的自定义", L"极低的资源占用", L"现代化的界面", L"全新控制中心与小组件" };
        static const WCHAR *const fd[4] = { L"位置、材质、图标、动效、右键菜单……几乎每个细节，都能按你的喜好调整。",
            L"体积小巧；空闲时自动释放内存，后台几乎不占 CPU。",
            L"毛玻璃与云母材质，深色 / 浅色跟随系统，动画流畅自然。",
            L"卡片可拖动混排、多种尺寸与深浅配色；新增媒体卡片、护眼、桌面方向，天气支持多城市标签。" };
        static const int gl[4] = { 1, 2, 15, 7 };
        float gap = (float)Sc(14), cwid = (cw - gap) / 2, chh = (float)Sc(108);
        for (int i = 0; i < 4; i++) {
            float x = pad + (i % 2) * (cwid + gap), y = cy + (i / 2) * (chh + gap);
            WlCard(g, x, y, cwid, chh);
            DcGlyph(g, gl[i], x + Sc(16), y + Sc(16), (float)Sc(34));
            DrawTextBox(g, ft[i], g_fontBold, x + Sc(62), y + Sc(14), cwid - Sc(76), (float)Sc(38), cText, TRUE);
            WlText(g, fd[i], g_font, x + Sc(16), y + Sc(58), cwid - Sc(32), chh - Sc(62), cSub, 0);
        }
    } else if (pg >= WL_INTRO1 && pg <= WL_INTRO3) {
        static const int tabs[3][4] = { { 1, 2, 5, -1 }, { 3, 4, 10, 11 }, { 6, 7, 9, 8 } };
        static const WCHAR *const nm[12] = { L"通用", L"个性化", L"位置与显示", L"交互动效", L"小组件", L"图标自定义", L"性能", L"配置与备份", L"关于", L"右键菜单配置", L"启动台", L"状态栏" };
        static const WCHAR *const ds[12] = { L"开机自启、语言与更新检查等基础选项。",
            L"Dock 的背景材质、颜色、图标样式与倒影；打开新手引导以外的外观都从这里开始。",
            L"Dock 放在哪条边、哪块显示器；自动隐藏，以及“最大化窗口避让 Dock”。",
            L"悬停放大、窗口最小化动画与触发角（鼠标停留多久触发，也在这里调）。",
            L"小组件库与桌面卡片。控制中心可拖动混排、1×1 到 2×2 多种尺寸，并有媒体、护眼等新卡片；右键小组件可直达它自己的设置页。",
            L"添加应用、文件夹与系统图标（回收站、资源管理器、启动台），批量更换图标。",
            L"查看占用、立即释放内存；文字描边、回弹动效、点亮光晕等耗电特效可在这里关闭。",
            L"导出 / 导入全部设置，换电脑也能一键恢复。",
            L"检查更新、版本信息，以及重新打开这份引导。",
            L"决定右键菜单里显示哪些命令，是否显示图标。",
            L"全屏或小窗的应用启动台，支持标签分组；右键图标可设置图标，添加应用后会停留在当前页。",
            L"顶部状态栏：显示方式、材质、要显示的组件及顺序；右键组件可直达它自己的设置页。" };
        const int *tl = tabs[pg - WL_INTRO1]; int n = pg == WL_INTRO3 ? 4 : (pg == WL_INTRO1 ? 3 : 4);
        float rh = (float)Sc(70), gap = (float)Sc(10);
        for (int i = 0; i < n; i++) {
            int t = tl[i]; if (t < 0) continue;
            float y = cy + i * (rh + gap);
            WlCard(g, pad, y, cw, rh);
            FillRR(g, g_uiDark ? ARGBC(255, 42, 44, 52) : ARGBC(255, 235, 238, 246), pad + Sc(16), y + (rh - Sc(38)) / 2, (float)Sc(38), (float)Sc(38), (float)Sc(10));
            if (TabIconOf(t) != 99) DrawTabIcon(g, TabIconOf(t), pad + Sc(16) + Sc(9), y + (rh - Sc(38)) / 2 + Sc(9), (float)Sc(20), g_uiDark ? cText : ac);
            DrawTextBox(g, nm[t], g_fontBold, pad + Sc(70), y + Sc(10), cw - Sc(90), (float)Sc(24), cText, TRUE);
            WlText(g, ds[t], g_font, pad + Sc(70), y + Sc(36), cw - Sc(90), (float)Sc(32), cSub, 0);
        }
        DrawTextBox(g, L"都在设置窗口左侧的选项卡里；在 Dock 上点右键即可打开设置。", g_font, pad, cy + n * (rh + gap) + Sc(4), cw, (float)Sc(26), cSub, TRUE);
    } else if (pg == WL_INTRO4) {
        WlText(g, L"如果你遇到了问题，或者有想要的功能，欢迎到 GitHub 提交 Issue、留言或点一个 Star——你的反馈会直接决定 MiniDock 往哪里走。", g_font, pad, cy, cw, (float)Sc(56), cSub, 0);
        float by = cy + Sc(86), bh = (float)Sc(64);
        WlCard(g, pad, by, cw, bh);
        BOOL hv = g_wlHover == WH_GH;
        if (hv) FillRR(g, WithA(cHover, 1.f), pad, by, cw, bh, (float)Sc(12));
        DrawTextBox(g, L"GitHub", g_fontBold, pad + Sc(20), by + Sc(8), cw * 0.3f, (float)Sc(24), cSub, TRUE);
        DrawTextBox(g, L"github.com/wang01116/MiniDock", g_fontBold, pad + Sc(20), by + Sc(32), cw - Sc(40), (float)Sc(26), ac, TRUE);
        WlHit(WH_GH, pad, by, cw, bh);
        WlText(g, L"点击上面的地址即可在浏览器中打开。接下来，选择一种适合你的使用方式。", g_font, pad, by + bh + Sc(20), cw, (float)Sc(30), cSub, 0);
    } else if (pg == WL_MODE) {
        WlText(g, L"之后随时可以在设置里调整，不会改动系统任务栏的任何设置。", g_font, pad, cy - Sc(8), cw, (float)Sc(26), cSub, 0);
        float gap = (float)Sc(18), cwid = (cw - gap) / 2, chh = (float)Sc(300), y = cy + Sc(26);
        for (int i = 0; i < 2; i++) {
            float x = pad + i * (cwid + gap); int id = i ? WH_MODE2 : WH_MODE1; BOOL hv = g_wlHover == id;
            WlCard(g, x, y, cwid, chh);
            if (hv) StrokeRR(g, ac, 2, x, y, cwid, chh, (float)Sc(12));
            WlSketch(g, x + Sc(14), y + Sc(14), cwid - Sc(28), (float)Sc(170), i == 1, i == 0);
            DrawTextBox(g, i ? L"Dock 栏 + 状态栏" : L"只用 Dock 栏", g_fontBold, x + Sc(16), y + Sc(194), cwid - Sc(32), (float)Sc(26), cText, TRUE);
            WlText(g, i ? L"Dock 与顶部状态栏同时显示；通知、时间日期、电池健康、输入法、控制中心、托盘依次排在状态栏右侧。"
                        : L"只显示毛玻璃 Dock，小组件在 Dock 右侧；你可以先挑好要打开的小组件。",
                   g_font, x + Sc(16), y + Sc(224), cwid - Sc(32), (float)Sc(70), cSub, 0);
            WlHit(id, x, y, cwid, chh);
        }
    } else {   /* WL_WIDGETS */
        WlText(g, L"点击选择要在 Dock 右侧显示的小组件，之后可以在设置 › 小组件里随时调整。", g_font, pad, cy - Sc(8), cw, (float)Sc(26), cSub, 0);
        int cols = 4; float gap = (float)Sc(10), tw = (cw - gap * (cols - 1)) / cols, th = (float)Sc(54), y0 = cy + Sc(24);
        for (int i = 0; i < g_wlNTile; i++) {
            float x = pad + (i % cols) * (tw + gap), y = y0 + (i / cols) * (th + gap);
            BOOL on = g_wlTog[i] != 0, hv = g_wlHover == WH_TILE0 + i;
            FillRR(g, on ? WithA(ac, 0.16f) : cCard, x, y, tw, th, (float)Sc(10));
            StrokeRR(g, on ? ac : (hv ? cSub : cLine), on ? 1.5f : 1.f, x, y, tw, th, (float)Sc(10));
            DcGlyph(g, g_wlTile[i]->glyph, x + Sc(10), y + (th - Sc(30)) / 2, (float)Sc(30));
            DrawTextBox(g, g_wlTile[i]->name, g_font, x + Sc(48), y, tw - Sc(56), th, cText, TRUE);
            WlHit(WH_TILE0 + i, x, y, tw, th);
        }
    }
    /* footer */
    float fy = H - Sc(34) - Sc(40), bh = (float)Sc(38);
    if (pg != WL_WIDGETS || TRUE) {
        BOOL hv = g_wlHover == WH_SKIP;
        DrawTextBox(g, L"跳过", g_font, pad, fy, (float)Sc(80), bh, hv ? cText : cSub, TRUE);
        WlHit(WH_SKIP, pad - Sc(6), fy, (float)Sc(80), bh);
    }
    float bw = (float)Sc(112), x2 = W - pad - bw;
    if (pg <= WL_INTRO4) {
        WlBtn(g, WH_NEXT, pg == WL_INTRO4 ? L"选择使用方式" : L"下一步", pg == WL_INTRO4 ? x2 - Sc(20) : x2, fy, pg == WL_INTRO4 ? bw + Sc(20) : bw, bh, TRUE);
        if (pg > 0) WlBtn(g, WH_PREV, L"上一步", (pg == WL_INTRO4 ? x2 - Sc(20) : x2) - bw - Sc(10), fy, bw, bh, FALSE);
    } else if (pg == WL_MODE) WlBtn(g, WH_PREV, L"上一步", x2, fy, bw, bh, FALSE);
    else { WlBtn(g, WH_DONE, L"进入 MiniDock", x2 - Sc(20), fy, bw + Sc(20), bh, TRUE); WlBtn(g, WH_PREV, L"上一步", x2 - Sc(20) - bw - Sc(10), fy, bw, bh, FALSE); }
    /* page dots */
    {
        int np = 7; float dx = W / 2.f - (np * Sc(14)) / 2.f;
        for (int i = 0; i < np; i++) { BOOL cur = i == pg; FillRR(g, cur ? ac : WithA(cSub, 0.35f), dx + i * Sc(14) + (cur ? 0 : Sc(2)), fy + bh / 2 - (cur ? Sc(3) : Sc(2)), cur ? (float)Sc(10) : (float)Sc(4), cur ? (float)Sc(6) : (float)Sc(4), (float)Sc(3)); }
    }
    GdipDeleteGraphics(g);
    if (mb) GdipDisposeImage(mb);
}

static void WlApply(int mode) {   /* mode 1: dock only, mode 2: dock + status bar; the Windows taskbar settings are never touched */
    cfg.bgMode=2;cfg.mode=0;cfg.reserve=1;cfg.sbMaxAvoid=1;cfg.sbOnly=0;
    cfg.minAnim=1;cfg.minStyle=1;cfg.preview=1;cfg.pvList=0;cfg.lpSmall=1;
    cfg.lgOn=cfg.lgDock=cfg.lgBar=cfg.lgPop=cfg.lgMenu=cfg.lgCard=cfg.lgLp=cfg.lgGrid=1;
    cfg.menuFrost=cfg.sbPopFrost=cfg.groupFrost=2;cfg.lpMat=cfg.sbMat=2;cfg.gridFrost=1;
    cfg.materialV2=1;
    SysAdd(SYS_EXPLORER); SysAdd(SYS_TRASH); SysAdd(SYS_LAUNCH);
    if (mode == 1) {
        cfg.statusBar = 0; cfg.wSide = 0;
        for (int i = 0; i < g_wlNTile; i++) *g_wlTile[i]->dock = g_wlTog[i] != 0;
    } else {
        cfg.statusBar = 1; cfg.sbShowMode = 0; cfg.sbMat = 2; cfg.sbFrost = 1;
        cfg.notifyW = 1; cfg.clock = 1; cfg.battW = 1; cfg.sbIme = 1; cfg.ctrlCenter = 1; cfg.trayW = 1;
        cfg.privW = 0; cfg.mediaW = 0; cfg.netW = 0; cfg.ttW = 0; cfg.hicW = 0; cfg.deskW = 0; cfg.powerW = 0; cfg.modeW = 0;
        static const int ord[SB_NORD] = { 6, 1, 5, 10, 8, 7, 9, 2, 3, 12, 4, 11, 13, 14, 15, 16, 17 };   /* right to left */
        for (int i = 0; i < SB_NORD; i++) g_sbOrder[i] = ord[i];
        g_sbOrderLoaded = TRUE; SbOrderSave();
    }
}
static void WlFinish(int mode) {
    if (mode) WlApply(mode);
    cfg.welcomed = 1;
    SaveSettingsOnly();
    HWND h = g_hwel; g_hwel = NULL;
    if (h) DestroyWindow(h);
    if (mode) { ApplySettings(); UpdateGeometry(); Kick(); }
    TrimMemSoon();
}
static void WlGo(int p) { g_wlPage = p; g_wlHover = -1; if (g_hwel) InvalidateRect(g_hwel, NULL, FALSE); }
static LRESULT CALLBACK WlProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        BOOL mica = MicaWanted();
        if (rc.right > 0 && rc.bottom > 0) {
            if (!g_wlBmp || g_wlW != rc.right || g_wlH != rc.bottom || mica != g_wlMica) {
                if (g_wlBmp) { SelectObject(g_wlDc, g_wlOld); DeleteObject(g_wlBmp); g_wlBmp = NULL; }
                g_wlBits = NULL;
                if (!g_wlDc) g_wlDc = CreateCompatibleDC(dc);
                if (mica) {
                    BITMAPINFO bi; ZeroMemory(&bi, sizeof bi);
                    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = rc.right; bi.bmiHeader.biHeight = -rc.bottom; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
                    g_wlBmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&g_wlBits, NULL, 0);
                } else g_wlBmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
                if (g_wlBmp) { g_wlOld = (HBITMAP)SelectObject(g_wlDc, g_wlBmp); g_wlW = rc.right; g_wlH = rc.bottom; g_wlMica = mica && g_wlBits != NULL; }
            }
            if (g_wlBmp) { WlPaint(g_wlDc, rc.right, rc.bottom); BitBlt(dc, 0, 0, rc.right, rc.bottom, g_wlDc, 0, 0, SRCCOPY); }
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT p = { (short)LOWORD(l), (short)HIWORD(l) }; int hv = -1;
        for (int i = 0; i < g_wlNHit; i++) if (PtInRect(&g_wlHit[i].r, p)) hv = g_wlHit[i].id;
        if (hv != g_wlHover) { g_wlHover = hv; InvalidateRect(h, NULL, FALSE); }
        SetCursor(LoadCursorW(NULL, hv >= 0 ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) return TRUE; break;
    case WM_LBUTTONUP: {
        POINT p = { (short)LOWORD(l), (short)HIWORD(l) }; int id = -1;
        for (int i = 0; i < g_wlNHit; i++) if (PtInRect(&g_wlHit[i].r, p)) id = g_wlHit[i].id;
        if (id < 0) return 0;
        if (id == WH_SKIP) WlFinish(0);
        else if (id == WH_PREV) WlGo(g_wlPage > 0 ? g_wlPage - 1 : 0);
        else if (id == WH_NEXT) WlGo(g_wlPage + 1);
        else if (id == WH_GH) ShellExecuteW(NULL, L"open", GH_REPO, NULL, NULL, SW_SHOWNORMAL);
        else if (id == WH_MODE1) { WlCollectTiles(); WlGo(WL_WIDGETS); }
        else if (id == WH_MODE2) WlFinish(2);
        else if (id == WH_DONE) WlFinish(1);
        else if (id >= WH_TILE0 && id < WH_TILE0 + g_wlNTile) { g_wlTog[id - WH_TILE0] = !g_wlTog[id - WH_TILE0]; InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) WlFinish(0);
        else if (w == VK_RIGHT && g_wlPage < WL_INTRO4) WlGo(g_wlPage + 1);
        else if (w == VK_LEFT && g_wlPage > 0) WlGo(g_wlPage - 1);
        return 0;
    case WM_SETTINGCHANGE:
        if (l && !lstrcmpW((LPCWSTR)l, L"ImmersiveColorSet")) { UpdateTheme(); DarkTitle(h); SetWindowChrome(h); InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_CLOSE: WlFinish(0); return 0;
    case WM_DESTROY:
        if (g_wlBmp) { SelectObject(g_wlDc, g_wlOld); DeleteObject(g_wlBmp); g_wlBmp = NULL; }
        if (g_wlDc) { DeleteDC(g_wlDc); g_wlDc = NULL; }
        if (g_wlFmt) { GdipDeleteStringFormat(g_wlFmt); g_wlFmt = NULL; }
        g_hwel = NULL;
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void ShowWelcome(void) {
    if (g_hwel) { ForceForeground(g_hwel); return; }
    static BOOL reg;
    if (!reg) {
        WNDCLASSW wc; ZeroMemory(&wc, sizeof wc);
        wc.hInstance = g_inst; wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
        wc.lpfnWndProc = WlProc; wc.lpszClassName = CLS_WELCOME; RegisterClassW(&wc); reg = TRUE;
    }
    UpdateTheme();
    WlCollectTiles();
    g_wlPage = 0; g_wlHover = -1;
    int W = Sc(780), H = Sc(580);
    RECT wa = g_mi.rcWork;
    if (W > wa.right - wa.left - Sc(20)) W = wa.right - wa.left - Sc(20);
    if (H > wa.bottom - wa.top - Sc(20)) H = wa.bottom - wa.top - Sc(20);
    RECT r = { 0, 0, W, H };
    AdjustWindowRect(&r, WS_CAPTION | WS_SYSMENU, FALSE);
    int ww = r.right - r.left, hh = r.bottom - r.top;
    int px = wa.left + ((wa.right - wa.left) - ww) / 2, py = wa.top + ((wa.bottom - wa.top) - hh) / 2;
    g_hwel = CreateWindowExW(0, CLS_WELCOME, L"欢迎使用 MiniDock", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, px, py, ww, hh, NULL, NULL, g_inst, NULL);
    if (!g_hwel) return;
    HideTaskbarButton(g_hwel);
    DarkTitle(g_hwel);
    SetWindowChrome(g_hwel);
    ShowWindow(g_hwel, SW_SHOWNORMAL);
    ForceForeground(g_hwel);
    InvalidateRect(g_hwel, NULL, FALSE);
}
