/* ======================= desktop cards (macOS-style desktop widgets) =======================
   Included once by minidock.c, after every widget it reads from.  Model:
     slot  = one window on the desktop.  A slot holds 1..DC_PER cards.
             mode 0 "stack": the cards share one rectangle, the mouse wheel flips through them
             mode 1 "board": the cards are laid out side by side inside one large card
     card  = one widget kind (clock, calendar, resources ...), drawn at the slot's size (stack) or its own size (board)
   Position is stored in grid cells (col,row) of the work area, so it survives a resolution change.
   Nothing exists while the feature is off: no window, no timer, no bitmap. */
#define DC_SLOTS 64   /* v2.9.7+: no practical limit on the number of desktop cards */
#define DC_PER 8
#define DC_UNIT 84      /* one grid cell, 96-dpi px (gutter included) */
#define DC_GAP 12
static int g_dcGapPx = DC_GAP;   /* v2.9.8: space between cards in 96-dpi px; 0 = flush */
#define DC_SH 16        /* shadow margin around the card */
#define DC_HITS 160
#define DC_CLS L"MiniDockDeskCard"
#define DC_TMR_ANIM 1
#define DC_TMR_TICK 2

enum { DK_CLOCK, DK_CAL, DK_RES, DK_NET, DK_BATT, DK_POWER, DK_DESK, DK_HIC, DK_TT, DK_NOTE, DK_TODO, DK_MEDIA, DK_PHOTO, DK_DEV, DK_CUST, DK_BOX, DK_WEATHER, DK_N };
enum { DS_S, DS_M, DS_L, DS_XL, DS_T, DS_N };   /* v2.9.4: DS_T = 2x1, one cell high */
static const int g_dcSw[DS_N] = { 2, 4, 4, 6, 2 }, g_dcSh[DS_N] = { 2, 2, 4, 4, 1 };
static const WCHAR *g_dcSzName[DS_N] = { L"小  2×2", L"中  4×2", L"大  4×4", L"特大  6×4", L"窄  2×1" };
static const WCHAR *g_dcKName[DK_N] = { L"时钟", L"日历", L"资源监视器", L"网速", L"电池健康", L"电源", L"返回桌面", L"隐藏桌面图标", L"课程表", L"速记", L"待办", L"媒体控制", L"照片墙", L"已连接的设备", L"自定义小组件", L"桌面盒子", L"天气" };
#define DSB(s) (1 << (s))
static const int g_dcKSz[DK_N] = {
    DSB(DS_T) | DSB(DS_S) | DSB(DS_M), DSB(DS_T) | DSB(DS_S) | DSB(DS_M) | DSB(DS_L), DSB(DS_T) | DSB(DS_S) | DSB(DS_M) | DSB(DS_L), DSB(DS_T) | DSB(DS_S) | DSB(DS_M),
    DSB(DS_T) | DSB(DS_S) | DSB(DS_M), DSB(DS_T) | DSB(DS_S) | DSB(DS_M), DSB(DS_T) | DSB(DS_S), DSB(DS_T) | DSB(DS_S),
    DSB(DS_T) | DSB(DS_M) | DSB(DS_L) | DSB(DS_XL), DSB(DS_T) | DSB(DS_S) | DSB(DS_M) | DSB(DS_L), DSB(DS_T) | DSB(DS_M) | DSB(DS_L), DSB(DS_T) | DSB(DS_S) | DSB(DS_M) | DSB(DS_L),
    DSB(DS_S) | DSB(DS_M) | DSB(DS_L), DSB(DS_T) | DSB(DS_S) | DSB(DS_M) | DSB(DS_L), DSB(DS_T) | DSB(DS_S) | DSB(DS_M) | DSB(DS_L),
    DSB(DS_T) | DSB(DS_S) | DSB(DS_M) | DSB(DS_L) | DSB(DS_XL),
    DSB(DS_T) | DSB(DS_S) | DSB(DS_M) | DSB(DS_L) };
static const int g_dcKDef[DK_N] = { DS_S, DS_L, DS_M, DS_S, DS_S, DS_S, DS_S, DS_S, DS_L, DS_M, DS_M, DS_M, DS_M, DS_S, DS_S, DS_M, DS_M };

enum { DA_OPEN = 1, DA_POWER, DA_TODO, DA_TODOADD, DA_CALNAV, DA_MD, DA_VAR, DA_CW, DA_BI, DA_BT, DA_BH, DA_BL, DA_BP };
typedef struct { RECT r; int act, arg, ci; } DcHit;
typedef struct {
    int used, mode, n, top, size, col, row, mat, op, blur;   /* mat/op/blur: -1 = follow the global setting */
    BYTE kind[DC_PER], csz[DC_PER];                          /* csz: the size a card has inside a board / after leaving a stack */
    int st[DC_PER];                                          /* per-card state (calendar month offset) */
    BYTE var[DC_PER];                                        /* v2.9.4: the card's style (page dots) */
    DWORD cid[DC_PER];                                       /* v2.9.5: id of a card that keeps its own settings (photo wall) */
    HWND hw; Canvas cv; int cw, ch;                          /* outer card size in px (shadow not included) */
    int px, py;                                              /* outer card position on screen */
    int fx, fy, tx, ty; DWORD ta;                            /* snap animation: from, to, start tick (0 = idle) */
    int drag, moved, sx, sy, ox, oy; DWORD lastDraw;         /* drag state */
    int dvOn, dvSide;                                        /* v4.0.0: 拖拽到卡片上时的叠放 / 组合示意（0 叠放 1 左 2 右 3 上 4 下） */
    int lock;                                                /* v3.3.1: 位置锁定：锁定后不能拖动或调整大小，样式仍可调整 */
    int rsz, redge, rsx, rsy, rszW0, rszH0, rszApplied;      /* v3.3.1: 拖拽边缘调整大小（redge 1 右 / 2 下 / 3 右下） */
    int fw, fh;                                              /* v3.3.1: 任意尺寸——拖拽得到的实际宽高（px），0 表示仍按预设档位 */

    int hover, tracking;
    int prevTop, slideDir; DWORD slideT;                     /* wheel animation */
    int armAct; DWORD armT;                                  /* power card: the button that waits for a second click */
    int nh; DcHit h[DC_HITS];
} DcSlot;
static DcSlot g_dcs[DC_SLOTS];
static struct { DcSlot *s; int ci, idx, on; POINT pt; } g_bxP;   /* v2.9.6: press on a box icon (a click opens it, a pull drags the file out) */

static int g_dcFollow;   /* v2.9.4: card colour follows the widget theme colour */
static int g_dcOn, g_dcMat, g_dcBlur = 90, g_dcOp = 88, g_dcColD = -1, g_dcColL = -1, g_dcRad = 22;
static BOOL g_dcLoaded, g_dcShown;
static HWND g_dcCtl;
static int g_dcBusy, g_dcPend, g_dcLastDark = -1, g_dcLastDpi;
static float g_dcAk = 1.f;
static RECT g_dcWorkLast;
static DWORD g_dcWallStamp;

static ARGB DcK(ARGB c) { if (g_dcAk >= 0.999f) return c; return (c & 0x00FFFFFFu) | ((ARGB)((float)(c >> 24) * g_dcAk) << 24); }

/* ---------- fonts (pixel size -> font; freed with the module) ---------- */
static GpFont *g_dcF[40]; static int g_dcFs[40], g_dcFb[40], g_dcNF;
static GpFont *DcFont(int px, int bold) {
    if (px < 6) px = 6;
    for (int i = 0; i < g_dcNF; i++) if (g_dcFs[i] == px && g_dcFb[i] == bold) return g_dcF[i];
    if (!g_fam || g_dcNF >= 40) return bold ? g_fontBold : g_font;
    GpFont *f = NULL;
    GdipCreateFont(g_fam, (REAL)px, bold ? 1 : 0, 2, &f);
    if (!f) return bold ? g_fontBold : g_font;
    g_dcF[g_dcNF] = f; g_dcFs[g_dcNF] = px; g_dcFb[g_dcNF] = bold; g_dcNF++;
    return f;
}
static void DcFontsFree(void) { for (int i = 0; i < g_dcNF; i++) if (g_dcF[i]) GdipDeleteFont(g_dcF[i]); g_dcNF = 0; }

/* ---------- settings storage ---------- */
static void DcLoad(void) {
    if (g_dcLoaded) return;
    g_dcLoaded = TRUE;
    g_dcOn = 0;   /* MiniDock Slim: desktop cards are removed, ignore imported upstream setting */
    g_dcMat = GetPrivateProfileIntW(L"DeskCards", L"Mat", 0, g_ini) ? 1 : 0;
    g_dcBlur = GetPrivateProfileIntW(L"DeskCards", L"Blur", 90, g_ini);
    g_dcOp = GetPrivateProfileIntW(L"DeskCards", L"Op", 88, g_ini);
    g_dcColD = (int)GetPrivateProfileIntW(L"DeskCards", L"ColD", -1, g_ini);
    g_dcColL = (int)GetPrivateProfileIntW(L"DeskCards", L"ColL", -1, g_ini);
    g_dcRad = GetPrivateProfileIntW(L"DeskCards", L"Rad", 22, g_ini);
    g_dcGapPx = GetPrivateProfileIntW(L"DeskCards", L"Gap", DC_GAP, g_ini); if (g_dcGapPx < 0 || g_dcGapPx > 40) g_dcGapPx = DC_GAP;
    g_dcFollow = GetPrivateProfileIntW(L"DeskCards", L"Follow", 0, g_ini) ? 1 : 0;
    if (g_dcBlur < 0) g_dcBlur = 0; if (g_dcBlur > 200) g_dcBlur = 200;
    if (g_dcOp < 10) g_dcOp = 10; if (g_dcOp > 100) g_dcOp = 100;
    if (g_dcRad < 6) g_dcRad = 6; if (g_dcRad > 40) g_dcRad = 40;
    for (int i = 0; i < DC_SLOTS; i++) {
        WCHAR k[8], v[200];
        wsprintfW(k, L"S%d", i);
        GetPrivateProfileStringW(L"DeskCards", k, L"", v, 200, g_ini);
        if (!v[0]) continue;
        DcSlot *s = &g_dcs[i];
        WCHAR *p = v;
        s->mode = PInt(&p); s->top = PInt(&p); s->size = PInt(&p); s->col = PInt(&p); s->row = PInt(&p); s->mat = PInt(&p); s->op = PInt(&p); s->blur = PInt(&p);
        if (*p == L'|') p++;
        s->n = 0;
        while (*p && s->n < DC_PER) {
            int kd = (int)wcstol(p, &p, 10), sz = DS_S, vr = 0; DWORD cd = 0;
            if (*p == L':') { p++; sz = (int)wcstol(p, &p, 10); }
            if (*p == L':') { p++; vr = (int)wcstol(p, &p, 10); }
            if (*p == L':') { p++; cd = (DWORD)wcstoul(p, &p, 16); }
            if (kd >= 0 && kd < DK_N) { if (sz < 0 || sz >= DS_N || !(g_dcKSz[kd] & DSB(sz))) sz = g_dcKDef[kd]; s->kind[s->n] = (BYTE)kd; s->csz[s->n] = (BYTE)sz; s->var[s->n] = (BYTE)(vr < 0 || vr > 7 ? 0 : vr); s->cid[s->n] = cd; s->n++; }
            while (*p && *p != L',') p++;
            if (*p == L',') p++;
        }
        if (s->n < 1) { ZeroMemory(s, sizeof *s); continue; }
        if (s->mode != 1 || s->n < 2) s->mode = 0;
        if (s->top < 0 || s->top >= s->n) s->top = 0;
        if (s->size < 0 || s->size >= DS_N) s->size = s->csz[0];
        s->used = 1;
        { WCHAR lk[8]; wsprintfW(lk, L"L%d", i); s->lock = GetPrivateProfileIntW(L"DeskCards", lk, 0, g_ini) ? 1 : 0; }   /* v3.3.1: 位置锁定，单独键保存，兼容旧配置 */
        { WCHAR fk[8], fv[24] = L""; wsprintfW(fk, L"F%d", i); GetPrivateProfileStringW(L"DeskCards", fk, L"", fv, 24, g_ini);
          if (fv[0]) { WCHAR *q = fv; s->fw = (int)wcstol(q, &q, 10); if (*q == L',') q++; s->fh = (int)wcstol(q, &q, 10); } }   /* v3.3.1: 任意尺寸 */
    }
}
static void DcSaveCfg(void) {
    WCHAR v[24];
    wsprintfW(v, L"%d", g_dcOn); WritePrivateProfileStringW(L"DeskCards", L"On", v, g_ini);
    wsprintfW(v, L"%d", g_dcMat); WritePrivateProfileStringW(L"DeskCards", L"Mat", v, g_ini);
    wsprintfW(v, L"%d", g_dcBlur); WritePrivateProfileStringW(L"DeskCards", L"Blur", v, g_ini);
    wsprintfW(v, L"%d", g_dcOp); WritePrivateProfileStringW(L"DeskCards", L"Op", v, g_ini);
    wsprintfW(v, L"%d", g_dcColD); WritePrivateProfileStringW(L"DeskCards", L"ColD", v, g_ini);
    wsprintfW(v, L"%d", g_dcColL); WritePrivateProfileStringW(L"DeskCards", L"ColL", v, g_ini);
    wsprintfW(v, L"%d", g_dcRad); WritePrivateProfileStringW(L"DeskCards", L"Rad", v, g_ini);
    wsprintfW(v, L"%d", g_dcGapPx); WritePrivateProfileStringW(L"DeskCards", L"Gap", v, g_ini);
    wsprintfW(v, L"%d", g_dcFollow); WritePrivateProfileStringW(L"DeskCards", L"Follow", v, g_ini);
}
static void DcSaveSlots(void) {
    for (int i = 0; i < DC_SLOTS; i++) {
        WCHAR k[8], v[200]; DcSlot *s = &g_dcs[i];
        wsprintfW(k, L"S%d", i);
        if (!s->used) { WritePrivateProfileStringW(L"DeskCards", k, NULL, g_ini); WCHAR lk[8]; wsprintfW(lk, L"L%d", i); WritePrivateProfileStringW(L"DeskCards", lk, NULL, g_ini); continue; }
        int n = wsprintfW(v, L"%d,%d,%d,%d,%d,%d,%d,%d|", s->mode, s->top, s->size, s->col, s->row, s->mat, s->op, s->blur);
        for (int c = 0; c < s->n; c++) n += wsprintfW(v + n, L"%s%d:%d:%d:%X", c ? L"," : L"", (int)s->kind[c], (int)s->csz[c], (int)s->var[c], s->cid[c]);
        WritePrivateProfileStringW(L"DeskCards", k, v, g_ini);
        { WCHAR lk[8], lv[8]; wsprintfW(lk, L"L%d", i); wsprintfW(lv, L"%d", s->lock ? 1 : 0); WritePrivateProfileStringW(L"DeskCards", lk, lv, g_ini); }   /* v3.3.1: 位置锁定 */
        { WCHAR fk[8], fv[24]; wsprintfW(fk, L"F%d", i); wsprintfW(fv, L"%d,%d", s->fw, s->fh); WritePrivateProfileStringW(L"DeskCards", fk, fv, g_ini); }   /* v3.3.1: 任意尺寸 */
    }
}

/* ---------- geometry ---------- */
#define DC_UNPLACED (-30000)   /* v2.9.8: cells can be negative now (a monitor to the left of / above the dock's), so "no place yet" needs its own value */
typedef struct { RECT mon, work; int ox, oy, unit, gap, cols, rows, sh, cmin, rmin, pcols, prows; } DcGeo;   /* mon = the whole virtual screen; cols / rows = the end of the grid, cmin / rmin = its start (may be negative); pcols / prows = the dock monitor's own part */
static void DcGeoGet(DcGeo *G) {
    MonList ml; ZeroMemory(&ml, sizeof ml);
    EnumDisplayMonitors(NULL, NULL, MonListProc, (LPARAM)&ml);
    POINT z = { 0, 0 };
    HMONITOR hm = (cfg.monitor >= 0 && cfg.monitor < ml.n) ? ml.m[cfg.monitor] : MonitorFromPoint(z, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi; ZeroMemory(&mi, sizeof mi); mi.cbSize = sizeof mi;
    if (!GetMonitorInfoW(hm, &mi)) { SetRect(&mi.rcMonitor, 0, 0, 1280, 720); mi.rcWork = mi.rcMonitor; }
    G->work = mi.rcWork;
    G->unit = Sc(DC_UNIT); G->gap = Sc(g_dcGapPx); G->sh = Sc(DC_SH);
    int mg = Sc(16);
    G->ox = G->work.left + mg; G->oy = G->work.top + mg;
    G->pcols = (G->work.right - G->work.left - 2 * mg + G->gap) / G->unit;
    G->prows = (G->work.bottom - G->work.top - 2 * mg + G->gap) / G->unit;
    if (G->pcols < 2) G->pcols = 2;
    if (G->prows < 2) G->prows = 2;
    /* v2.9.8: the grid spans every monitor, so a card can be dragged onto the other screen; it still starts at the dock monitor's corner, so saved places do not move */
    RECT vs = mi.rcMonitor, vw = mi.rcWork;
    for (int i = 0; i < ml.n; i++) { MONITORINFO m2; ZeroMemory(&m2, sizeof m2); m2.cbSize = sizeof m2; if (!GetMonitorInfoW(ml.m[i], &m2)) continue; UnionRect(&vs, &vs, &m2.rcMonitor); UnionRect(&vw, &vw, &m2.rcWork); }
    G->mon = vs;
    G->cmin = vw.left < G->ox ? -((G->ox - vw.left + G->unit - 1) / G->unit) : 0;
    G->rmin = vw.top < G->oy ? -((G->oy - vw.top + G->unit - 1) / G->unit) : 0;
    G->cols = (vw.right - G->ox + G->gap) / G->unit;
    G->rows = (vw.bottom - G->oy + G->gap) / G->unit;
    if (G->cols < G->pcols) G->cols = G->pcols;
    if (G->rows < G->prows) G->rows = G->prows;
}
/* board layout: cards flow left to right in rows of bw cells */
static int DcBoardCols(const DcSlot *s) { for (int i = 0; i < s->n; i++) if (s->csz[i] == DS_XL) return 6; return 4; }
static void DcBoardLay(const DcSlot *s, int pos[DC_PER][4], int *cols, int *rows) {
    int bw = DcBoardCols(s), cx = 0, cy = 0, rh = 0;
    for (int i = 0; i < s->n; i++) {
        int w = g_dcSw[s->csz[i]], h = g_dcSh[s->csz[i]];
        if (w > bw) w = bw;
        if (cx + w > bw) { cx = 0; cy += rh; rh = 0; }
        pos[i][0] = cx; pos[i][1] = cy; pos[i][2] = w; pos[i][3] = h;
        cx += w; if (h > rh) rh = h;
    }
    *cols = bw; *rows = cy + rh;
}
static void DcSpan(const DcSlot *s, int *cw, int *ch) {
    if (s->mode == 1 && s->n > 1) { int pos[DC_PER][4]; DcBoardLay(s, pos, cw, ch); return; }
    int z = s->size < 0 || s->size >= DS_N ? DS_S : s->size;
    *cw = g_dcSw[z]; *ch = g_dcSh[z];
}
static int DcPad(const DcSlot *s) { return (s->mode == 1 && s->n > 1) ? Sc(6) : 0; }
static void DcClampCell(const DcGeo *G, const DcSlot *s, int *col, int *row) {
    int cw, ch; DcSpan(s, &cw, &ch);
    if (*col > G->cols - cw) *col = G->cols - cw;
    if (*row > G->rows - ch) *row = G->rows - ch;
    if (*col < G->cmin) *col = G->cmin;
    if (*row < G->rmin) *row = G->rmin;
}
static BOOL DcFree(const DcGeo *G, const DcSlot *me, int col, int row, int cw, int ch) {
    if (col < G->cmin || row < G->rmin || col + cw > G->cols || row + ch > G->rows) return FALSE;
    for (int i = 0; i < DC_SLOTS; i++) {
        const DcSlot *o = &g_dcs[i];
        if (!o->used || o == me) continue;
        int ow, oh; DcSpan(o, &ow, &oh);
        if (col < o->col + ow && o->col < col + cw && row < o->row + oh && o->row < row + ch) return FALSE;
    }
    return TRUE;
}
/* nearest free cell to (col,row) for a slot of this span; FALSE when the desktop is full */
static BOOL DcFindFree(const DcGeo *G, const DcSlot *me, int col, int row, int cw, int ch, int *oc, int *orow) {
    int best = 0x7FFFFFFF; BOOL ok = FALSE;
    for (int r = G->rmin; r + ch <= G->rows; r++)
        for (int c = G->cmin; c + cw <= G->cols; c++) {
            if (!DcFree(G, me, c, r, cw, ch)) continue;
            int d = (c - col) * (c - col) + (r - row) * (r - row);
            if (d < best) { best = d; *oc = c; *orow = r; ok = TRUE; }
        }
    return ok;
}
static void DcPlaceDefault(const DcGeo *G, const DcSlot *me, int cw, int ch, int *oc, int *orow) {   /* top-right corner first, like macOS */
    for (int c = G->pcols - cw; c >= 0; c -= 1)   /* the dock's monitor first, from its top right corner */
        for (int r = 0; r + ch <= G->prows; r++) if (DcFree(G, me, c, r, cw, ch)) { *oc = c; *orow = r; return; }
    for (int c = G->cols - cw; c >= G->cmin; c -= 1)   /* then the other monitors */
        for (int r = G->rmin; r + ch <= G->rows; r++) if (DcFree(G, me, c, r, cw, ch)) { *oc = c; *orow = r; return; }
    {   /* the desktop is full: the card goes on top of the others, each new one a little further down and left, so it is never refused */
        int used = 0; for (int i = 0; i < DC_SLOTS; i++) if (g_dcs[i].used && &g_dcs[i] != me) used++;
        int k = used % 5, c0 = G->pcols - cw - k, r0 = k; if (c0 < 0) c0 = 0; if (r0 + ch > G->prows) r0 = G->prows - ch < 0 ? 0 : G->prows - ch;
        *oc = c0; *orow = r0;
    }
}
static void DcOuterRect(const DcGeo *G, const DcSlot *s, int col, int row, int *x, int *y, int *w, int *h) {
    int cw, ch, pad = DcPad(s); DcSpan(s, &cw, &ch);
    *x = G->ox + col * G->unit - pad; *y = G->oy + row * G->unit - pad;
    *w = cw * G->unit - G->gap + 2 * pad; *h = ch * G->unit - G->gap + 2 * pad;
}

/* ---------- wallpaper texture for the frosted material ----------
   Cards sit directly above the desktop, so what is behind them is the wallpaper: it is loaded once at 1/6 size, blurred and tinted per blur level
   and cached (at most 3 levels).  No screen capture, so a window lying over the card never ends up in the glass. */
static int g_dcWs = 6;   /* wallpaper texture: 1/6 of the screen for frosted cards, 1/3 for liquid glass (sharper) */
typedef struct { int blur, dark; DWORD tick; Canvas cv; } DcTex;
static DcTex g_dcTex[3];
static Canvas g_dcWall; static BOOL g_dcWallOk; static RECT g_dcWallMon;
static void DcTexFree(void) { for (int i = 0; i < 3; i++) { CanvasFree(&g_dcTex[i].cv); ZeroMemory(&g_dcTex[i], sizeof g_dcTex[i]); } }
static void DcWallFree(void) { DcTexFree(); CanvasFree(&g_dcWall); g_dcWallOk = FALSE; }
static BOOL DcWallPath(WCHAR *out) {
    out[0] = 0;
    SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, out, 0);
    if (!out[0] || GetFileAttributesW(out) == INVALID_FILE_ATTRIBUTES) {
        WCHAR t[MAX_PATH];
        ExpandEnvironmentStringsW(L"%APPDATA%\\Microsoft\\Windows\\Themes\\TranscodedWallpaper", t, MAX_PATH);
        if (GetFileAttributesW(t) != INVALID_FILE_ATTRIBUTES) lstrcpynW(out, t, MAX_PATH); else out[0] = 0;
    }
    return out[0] != 0;
}
static DWORD DcWallSig(void) {   /* changes when the wallpaper file or its mode changes */
    WCHAR p[MAX_PATH]; WIN32_FILE_ATTRIBUTE_DATA fa; DWORD sig = 17;
    if (DcWallPath(p) && GetFileAttributesExW(p, GetFileExInfoStandard, &fa)) sig = fa.ftLastWriteTime.dwLowDateTime ^ (fa.nFileSizeLow * 31u);
    for (WCHAR *q = p; *q; q++) sig = sig * 131u + (DWORD)*q;
    WCHAR sty[8] = L""; DWORD n = sizeof sty;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"WallpaperStyle", RRF_RT_REG_SZ, NULL, sty, &n) == ERROR_SUCCESS) sig = sig * 131u + (DWORD)_wtoi(sty);
    sig ^= GetSysColor(COLOR_DESKTOP) << 3;
    return sig;
}
static BOOL DcWallBuild(const DcGeo *G) {
    CanvasFree(&g_dcWall); g_dcWallOk = FALSE;
    g_dcWs = LgOn(GS_CARD) ? 3 : 6;
    int w = (G->mon.right - G->mon.left) / g_dcWs, h = (G->mon.bottom - G->mon.top) / g_dcWs;
    if (w < 32) w = 32; if (h < 32) h = 32;
    if (!CanvasNew(&g_dcWall, w, h)) return FALSE;
    COLORREF bc = GetSysColor(COLOR_DESKTOP);
    GdipGraphicsClear(g_dcWall.g, ARGBC(255, GetRValue(bc), GetGValue(bc), GetBValue(bc)));
    WCHAR path[MAX_PATH]; GpBitmap *bmp = NULL;
    if (DcWallPath(path)) GdipCreateBitmapFromFile(path, &bmp);
    if (bmp) {
        UINT iw = 0, ih = 0;
        GdipGetImageWidth(bmp, &iw); GdipGetImageHeight(bmp, &ih);
        if (iw && ih) {
            WCHAR sty[8] = L"10", til[8] = L"0"; DWORD n = sizeof sty, n2 = sizeof til;
            RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"WallpaperStyle", RRF_RT_REG_SZ, NULL, sty, &n);
            RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"TileWallpaper", RRF_RT_REG_SZ, NULL, til, &n2);
            int style = _wtoi(sty); if (_wtoi(til) == 1) style = 0;
            float fw = (float)w, fh = (float)h, sx = fw / iw, sy = fh / ih, dw, dh;
            if (style == 2) { dw = fw; dh = fh; }
            else if (style == 6) { float k = sx < sy ? sx : sy; dw = iw * k; dh = ih * k; }
            else if (style == 0) { dw = (float)iw / g_dcWs; dh = (float)ih / g_dcWs; }   /* centre: real size */
            else { float k = sx > sy ? sx : sy; dw = iw * k; dh = ih * k; }            /* fill / span / tile: cover the screen */
            GdipDrawImageRectRect(g_dcWall.g, bmp, (fw - dw) / 2, (fh - dh) / 2, dw, dh, 0, 0, (REAL)iw, (REAL)ih, 2, g_attr, NULL, NULL);
        }
        GdipDisposeImage(bmp);
    }
    g_dcWallMon = G->mon; g_dcWallOk = TRUE; g_dcWallStamp = DcWallSig();
    return TRUE;
}
static Canvas *DcTexGet(const DcGeo *G, int blur, BOOL dark) {
    BOOL lg = LgOn(GS_CARD);
    if (g_dcWallOk && g_dcWs != (lg ? 3 : 6)) DcWallFree();
    if (!g_dcWallOk && !DcWallBuild(G)) return NULL;
    if (lg) blur = 1000 + cfg.lgBlur;   /* one shared liquid-glass blur; doubles as the cache key */
    for (int i = 0; i < 3; i++) if (g_dcTex[i].cv.bits && g_dcTex[i].blur == blur && g_dcTex[i].dark == dark) { g_dcTex[i].tick = GetTickCount(); return &g_dcTex[i].cv; }
    int k = 0;
    for (int i = 0; i < 3; i++) { if (!g_dcTex[i].cv.bits) { k = i; break; } if (g_dcTex[i].tick < g_dcTex[k].tick) k = i; }
    DcTex *e = &g_dcTex[k];
    CanvasFree(&e->cv);
    int w = g_dcWall.w, h = g_dcWall.h2;
    if (!CanvasNew(&e->cv, w, h)) return NULL;
    memcpy(e->cv.bits, g_dcWall.bits, (size_t)w * h * 4);
    int tr = dark ? 26 : 248, tg = dark ? 27 : 249, tb = dark ? 32 : 252, tt = dark ? 92 : 122;
    GlassFilter(e->cv.bits, w, h, lg ? LgRadius(3) : blur * 22 / 200, lg ? 340 : 300, tr, tg, tb, lg ? tt * 34 / 100 : tt);
    e->blur = blur; e->dark = dark; e->tick = GetTickCount();
    return &e->cv;
}

/* ---------- look of one slot ---------- */
typedef struct { int mat, op, blur; BOOL dark; ARGB solid, ink, sub, acc, line, tint; } DcLook;
static void DcLookOf(const DcSlot *s, DcLook *L) {
    L->mat = s->mat >= 0 ? (s->mat ? 1 : 0) : g_dcMat;
    L->op = s->op >= 10 ? s->op : g_dcOp; if (L->op > 100) L->op = 100;
    L->blur = s->blur >= 0 ? s->blur : g_dcBlur; if (L->blur > 200) L->blur = 200;
    L->dark = AppearanceDark(cfg.deskAppearance) ? TRUE : FALSE;
    int cr = AppearanceDark(cfg.deskAppearance) ? g_dcColD : g_dcColL, R, G, B;
    if (cr < 0) { if (AppearanceDark(cfg.deskAppearance)) { R = 38; G = 40; B = 48; } else { R = 250; G = 250; B = 253; } }
    else { R = GetRValue(cr); G = GetGValue(cr); B = GetBValue(cr); }
    L->tint = 0;
    if (g_dcFollow && cfg.wColorOn && cfg.wTheme >= 0) {   /* v2.9.4: the card takes the widget theme colour: a tinted solid, or a colour wash over the glass */
        int tr = GetRValue(cfg.wTheme), tg = GetGValue(cfg.wTheme), tb = GetBValue(cfg.wTheme);
        if (L->mat == 1) { int k = AppearanceDark(cfg.deskAppearance) ? 34 : 14; R = (tr * k + (AppearanceDark(cfg.deskAppearance) ? 30 : 255) * (100 - k)) / 100; G = (tg * k + (AppearanceDark(cfg.deskAppearance) ? 32 : 255) * (100 - k)) / 100; B = (tb * k + (AppearanceDark(cfg.deskAppearance) ? 40 : 255) * (100 - k)) / 100; }
        else L->tint = ARGBC(AppearanceDark(cfg.deskAppearance) ? 74 : 46, tr, tg, tb);
    }
    L->solid = ARGBC(255, R, G, B);
    BOOL lightInk = L->mat == 1 ? ((299 * R + 587 * G + 114 * B) / 1000 < 140) : L->dark;
    if (lightInk) { L->ink = ARGBC(255, 247, 247, 250); L->sub = ARGBC(165, 235, 237, 245); L->line = ARGBC(44, 255, 255, 255); }
    else { L->ink = ARGBC(255, 26, 28, 36); L->sub = ARGBC(160, 40, 44, 56); L->line = ARGBC(40, 0, 0, 0); }
    L->acc = PopTheme(0, -1, ARGBC(255, 10, 132, 255));
}

/* ---------- tiny drawing helpers ---------- */
static void DcEll(GpGraphics *g, ARGB c, float x, float y, float w, float h) {
    GpBrush *b = NULL;
    if (GdipCreateSolidFill(DcK(c), &b) != 0 || !b) return;
    GdipFillEllipse(g, b, x, y, w, h); GdipDeleteBrush(b);
}
static void DcLn(GpGraphics *g, ARGB c, float wd, float x1, float y1, float x2, float y2) {
    GpPen *p = NULL;
    if (GdipCreatePen1(DcK(c), wd, 2, &p) != 0 || !p) return;
    GdipSetPenStartCap(p, 2); GdipSetPenEndCap(p, 2);
    GdipDrawLine(g, p, x1, y1, x2, y2); GdipDeletePen(p);
}
static void DcRing(GpGraphics *g, float cx, float cy, float r, float th, float frac, ARGB track, ARGB col) {
    GpPen *p = NULL;
    if (frac < 0.f) frac = 0.f; if (frac > 1.f) frac = 1.f;
    if (GdipCreatePen1(DcK(track), th, 2, &p) == 0 && p) { GdipDrawEllipse(g, p, cx - r, cy - r, r * 2, r * 2); GdipDeletePen(p); }
    if (frac > 0.003f && GdipCreatePen1(DcK(col), th, 2, &p) == 0 && p) {
        GdipSetPenStartCap(p, 2); GdipSetPenEndCap(p, 2);
        GdipDrawArc(g, p, cx - r, cy - r, r * 2, r * 2, -90.f, 359.f * frac);
        GdipDeletePen(p);
    }
}
static void DcRR(GpGraphics *g, ARGB c, float x, float y, float w, float h, float r) { FillRR(g, DcK(c), x, y, w, h, r); }
static void DcTx(GpGraphics *g, const WCHAR *t, int px, int bold, float x, float y, float w, float h, ARGB c, int al) {   /* al 0 left, 1 centre, 2 right */
    GpFont *f = DcFont(px, bold);
    if (al == 0) DrawTextBox(g, t, f, x, y, w, h, DcK(c), TRUE);
    else if (al == 1) DrawCentered(g, t, f, x, y, w, h, DcK(c));
    else DrawTextBoxR(g, t, f, x, y, w, h, DcK(c));
}
static void DcFit(GpGraphics *g, const WCHAR *in, GpFont *f, float maxW, WCHAR *out, int cch) {   /* shorten with an ellipsis so the text fits maxW */
    lstrcpynW(out, in, cch);
    if (maxW <= 4.f) { out[0] = 0; return; }
    int n = lstrlenW(out);
    if (TextWidth(g, out, f) <= maxW) return;
    while (n > 1) { n--; out[n] = L'…'; out[n + 1] = 0; if (TextWidth(g, out, f) <= maxW) return; out[n] = 0; }
}
static void DcHitAdd(DcSlot *s, float x, float y, float w, float h, int act, int arg, int ci) {
    if (s->nh >= DC_HITS) return;
    DcHit *t = &s->h[s->nh++];
    t->r.left = (int)x; t->r.top = (int)y; t->r.right = (int)(x + w); t->r.bottom = (int)(y + h); t->act = act; t->arg = arg; t->ci = ci;
}
static void DcSpark(GpGraphics *g, const float *v, int n, int head, float x, float y, float w, float h, float maxv, ARGB col) {   /* ring buffer, oldest first */
    if (n < 2 || w < 4.f || h < 4.f) return;
    if (maxv < 1.f) maxv = 1.f;
    GpPath *p = NULL; float px = 0, py = 0, fx = 0;
    if (GdipCreatePath(0, &p) != 0 || !p) return;
    for (int i = 0; i < n; i++) {
        float val = v[(head + i) % n]; if (val > maxv) val = maxv; if (val < 0.f) val = 0.f;
        float cx = x + w * i / (float)(n - 1), cy = y + h - h * val / maxv;
        if (i == 0) { fx = cx; } else GdipAddPathLine(p, px, py, cx, cy);
        px = cx; py = cy;
    }
    GdipAddPathLine(p, px, py, px, y + h); GdipAddPathLine(p, px, y + h, fx, y + h); GdipClosePathFigure(p);
    GpBrush *b = NULL;
    if (GdipCreateSolidFill(DcK((col & 0x00FFFFFFu) | 0x40000000u), &b) == 0 && b) { GdipFillPath(g, b, p); GdipDeleteBrush(b); }
    GdipDeletePath(p);
    for (int i = 1; i < n; i++) {
        float a = v[(head + i - 1) % n], c2 = v[(head + i) % n];
        if (a > maxv) a = maxv; if (c2 > maxv) c2 = maxv; if (a < 0.f) a = 0.f; if (c2 < 0.f) c2 = 0.f;
        DcLn(g, col, 1.6f, x + w * (i - 1) / (float)(n - 1), y + h - h * a / maxv, x + w * i / (float)(n - 1), y + h - h * c2 / maxv);
    }
}

/* ---------- live data (sampled once a second, only for kinds that exist) ---------- */
#define DC_HIST 60
static float g_dcCpuH[DC_HIST], g_dcDnH[DC_HIST], g_dcUpH[DC_HIST];
static int g_dcHead, g_dcHistOn;
static ResU g_dcRes;
static struct { BattU *u; BOOL have; MiniDockBatteryHealth b; DWORD t; } g_dcBt;
static ToolU g_dcTool; static DWORD g_dcToolT; static BOOL g_dcToolOk;
static const WCHAR *g_dcWd[7] = { L"周日", L"周一", L"周二", L"周三", L"周四", L"周五", L"周六" };
static const WCHAR *g_dcWdLong[7] = { L"星期日", L"星期一", L"星期二", L"星期三", L"星期四", L"星期五", L"星期六" };

static BOOL DcHas(int kind) {
    for (int i = 0; i < DC_SLOTS; i++) if (g_dcs[i].used) for (int c = 0; c < g_dcs[i].n; c++) if (g_dcs[i].kind[c] == kind) return TRUE;
    return FALSE;
}
static void DcBattKick(void) {
    if (g_dcBt.u) return;
    if (g_dcBt.t && GetTickCount() - g_dcBt.t < 15 * 60 * 1000) return;
    BattU *u = (BattU *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(BattU));
    if (!u) return;
    u->ref = 2;
    HANDLE th = CreateThread(NULL, 0, BattThread, u, 0, NULL);
    if (th) { CloseHandle(th); g_dcBt.u = u; g_dcBt.t = GetTickCount() | 1; }
    else HeapFree(GetProcessHeap(), 0, u);
}
static void DcBattPoll(void) {
    if (!g_dcBt.u || !g_dcBt.u->done) return;
    g_dcBt.have = g_dcBt.u->ok; if (g_dcBt.have) g_dcBt.b = g_dcBt.u->b;
    BattRelease(g_dcBt.u); g_dcBt.u = NULL;
}
static void DcSample(void) {   /* one second of history for the resource / network cards */
    BOOL r = DcHas(DK_RES), n = DcHas(DK_NET);
    if (r) { ResRead(&g_dcRes); }
    if (n) NetPoll();
    if (r || n) {
        g_dcCpuH[g_dcHead] = (float)g_dcRes.cpu; g_dcDnH[g_dcHead] = (float)g_netRx; g_dcUpH[g_dcHead] = (float)g_netTx;
        g_dcHead = (g_dcHead + 1) % DC_HIST; g_dcHistOn = 1;
    }
    if (DcHas(DK_BATT)) { DcBattKick(); DcBattPoll(); }
}
static void DcToolEnsure(void) {
    DWORD now = GetTickCount();
    if (g_dcToolOk && now - g_dcToolT < 2500) return;
    ToolU t; ZeroMemory(&t, sizeof t);
    ToolLoad(&t);
    g_dcTool.nT = t.nT;
    for (int i = 0; i < 16; i++) { lstrcpynW(g_dcTool.todo[i], t.todo[i], 96); g_dcTool.done[i] = t.done[i]; }
    g_dcTool.remainMs = t.remainMs;
    g_dcToolOk = TRUE; g_dcToolT = now;
}
static void DcGB(ULONGLONG b, WCHAR *o) { ULONGLONG t = b * 10 / 1073741824ULL; wsprintfW(o, L"%d.%d GB", (int)(t / 10), (int)(t % 10)); }
static void DcLunar(int y, int m, int d, WCHAR *o) {
    Lunar L; o[0] = 0;
    if (SolarToLunar(y, m, d, &L)) wsprintfW(o, L"%s%s月%s", L.leap ? L"闰" : L"", g_lmon[L.m - 1], g_lday[L.d - 1]);
}
static void DcFmtMin(int m, WCHAR *o) { wsprintfW(o, L"%02d:%02d", (m / 60) % 24, m % 60); }

/* ---------- card faces ---------- */
#define PI_F 3.14159265f
static void DcAnalog(GpGraphics *g, float cx, float cy, float r, const DcLook *L, const SYSTEMTIME *st) {
    DcEll(g, L->dark ? ARGBC(40, 255, 255, 255) : ARGBC(34, 255, 255, 255), cx - r, cy - r, r * 2, r * 2);
    for (int i = 0; i < 60; i++) {
        float a = i * 6.f * PI_F / 180.f, c = cosf(a), s = sinf(a), l1 = (i % 5 == 0) ? r * 0.13f : r * 0.05f, r0 = r * 0.95f;
        DcLn(g, i % 5 == 0 ? L->ink : (L->sub & 0x00FFFFFFu) | 0x70000000u, i % 5 == 0 ? r * 0.035f : r * 0.018f, cx + c * (r0 - l1), cy + s * (r0 - l1), cx + c * r0, cy + s * r0);
    }
    if (r > Sc(34)) {
        static const WCHAR *nm[4] = { L"3", L"6", L"9", L"12" };
        for (int i = 0; i < 4; i++) {
            float a = (i == 3 ? -90.f : i * 90.f) * PI_F / 180.f, px = cx + cosf(a) * r * 0.66f, py = cy + sinf(a) * r * 0.66f, fs = r * 0.20f;
            DcTx(g, nm[i], (int)fs, 1, px - fs * 1.2f, py - fs * 0.8f, fs * 2.4f, fs * 1.6f, L->ink, 1);
        }
    }
    float hm = st->wHour % 12 + st->wMinute / 60.f, mn = st->wMinute + st->wSecond / 60.f, sc = (float)st->wSecond;
    float ah = (hm * 30.f - 90.f) * PI_F / 180.f, am = (mn * 6.f - 90.f) * PI_F / 180.f, as = (sc * 6.f - 90.f) * PI_F / 180.f;
    DcLn(g, L->ink, r * 0.085f, cx - cosf(ah) * r * 0.08f, cy - sinf(ah) * r * 0.08f, cx + cosf(ah) * r * 0.50f, cy + sinf(ah) * r * 0.50f);
    DcLn(g, L->ink, r * 0.060f, cx - cosf(am) * r * 0.10f, cy - sinf(am) * r * 0.10f, cx + cosf(am) * r * 0.78f, cy + sinf(am) * r * 0.78f);
    ARGB red = ARGBC(255, 255, 140, 40);
    DcLn(g, red, r * 0.025f, cx - cosf(as) * r * 0.16f, cy - sinf(as) * r * 0.16f, cx + cosf(as) * r * 0.86f, cy + sinf(as) * r * 0.86f);
    DcEll(g, red, cx - r * 0.065f, cy - r * 0.065f, r * 0.13f, r * 0.13f);
    DcEll(g, L->dark ? ARGBC(255, 30, 30, 34) : ARGBC(255, 250, 250, 252), cx - r * 0.025f, cy - r * 0.025f, r * 0.05f, r * 0.05f);
}
static void DcDrawClock(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    SYSTEMTIME st; GetLocalTime(&st); WCHAR t[64], t2[64];
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_CLOCK, ci);
    float pad = (float)Sc(12);
    if (size == DS_S) { float r = (w < h ? w : h) / 2 - pad; DcAnalog(g, x + w / 2, y + h / 2, r, L, &st); return; }
    float r = h / 2 - pad; DcAnalog(g, x + pad + r, y + h / 2, r, L, &st);
    float tx = x + pad * 2 + r * 2 + Sc(6), tw = x + w - pad - tx;
    wsprintfW(t, L"%02d:%02d", st.wHour, st.wMinute);
    DcTx(g, t, (int)(h * 0.30f), 1, tx, y + h * 0.14f, tw, h * 0.34f, L->ink, 0);
    wsprintfW(t, L"%d月%d日 %s", st.wMonth, st.wDay, g_dcWdLong[st.wDayOfWeek % 7]);
    DcTx(g, t, (int)(h * 0.105f), 0, tx, y + h * 0.52f, tw, h * 0.16f, L->ink, 0);
    DcLunar(st.wYear, st.wMonth, st.wDay, t2);
    DcTx(g, t2, (int)(h * 0.095f), 0, tx, y + h * 0.68f, tw, h * 0.15f, L->sub, 0);
}
static void DcDrawCal(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    SYSTEMTIME st; GetLocalTime(&st); WCHAR t[96], sl[32]; BOOL hl;
    ARGB red = ARGBC(255, 255, 69, 58), acc = PopTheme(cfg.calOwn, cfg.calCol, ARGBC(255, 255, 87, 34));
    CalLoad();
    int today = DaysFromCivil(st.wYear, st.wMonth, st.wDay), pad = Sc(14);
    if (size != DS_L) {
        float lw = size == DS_S ? w : w * 0.42f;
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_CAL, ci);
        wsprintfW(t, L"%s", g_dcWd[st.wDayOfWeek % 7]);
        DcTx(g, t, (int)(h * 0.12f), 1, x + pad, y + h * 0.09f, lw - pad * 2.f, h * 0.17f, red, 0);
        wsprintfW(t, L"%d", st.wDay);
        DcTx(g, t, (int)(h * 0.44f), 0, x + pad, y + h * 0.20f, lw - pad * 2.f, h * 0.50f, L->ink, 0);
        CalSub(st.wYear, st.wMonth, st.wDay, sl, &hl);
        wsprintfW(t, L"%d月 %s", st.wMonth, sl);
        DcTx(g, t, (int)(h * 0.095f), 0, x + pad, y + h * 0.74f, lw - pad * 2.f, h * 0.18f, L->sub, 0);
        if (size == DS_M) {
            float ex = x + lw + Sc(2), ew = x + w - pad - ex;
            DcRR(g, L->line, ex - Sc(8), y + pad, 1.f, h - pad * 2.f, 0.f);
            int order[8], no = 0;
            for (int i = 0; i < g_nev && no < 8; i++) if (CalEvOnDay(&g_ev[i], today)) order[no++] = i;
            for (int a = 0; a < no; a++) for (int b = a + 1; b < no; b++) if (g_ev[order[b]].sm < g_ev[order[a]].sm) { int q = order[a]; order[a] = order[b]; order[b] = q; }
            if (no == 0) DcTx(g, L"今天没有日程", (int)(h * 0.11f), 0, ex, y + h * 0.36f, ew, h * 0.2f, L->sub, 0);
            for (int i = 0; i < no && i < 3; i++) {
                float ry = y + pad + i * h * 0.29f; WCHAR tm[16], ft[80];
                DcRR(g, acc, ex, ry + h * 0.03f, 3.f, h * 0.19f, 1.5f);
                DcFmtMin(g_ev[order[i]].sm, tm);
                DcTx(g, g_ev[order[i]].title, (int)(h * 0.11f), 1, ex + Sc(9), ry, ew - Sc(9), h * 0.13f, L->ink, 0);
                DcTx(g, tm, (int)(h * 0.09f), 0, ex + Sc(9), ry + h * 0.125f, ew - Sc(9), h * 0.12f, L->sub, 0); (void)ft;
            }
        }
        return;
    }
    /* large: month grid with navigation */
    int off = s->st[ci], y0 = st.wYear, m0 = st.wMonth + off;
    while (m0 > 12) { m0 -= 12; y0++; }
    while (m0 < 1) { m0 += 12; y0--; }
    wsprintfW(t, L"%d年%d月", y0, m0);
    float hh = (float)Sc(34);
    DcTx(g, t, Sc(18), 1, x + pad, y + Sc(8), w * 0.5f, hh, L->ink, 0);
    DcHitAdd(s, x + pad, y + Sc(8), w * 0.5f, hh, DA_CALNAV, 0, ci);
    float bw = (float)Sc(30);
    for (int i = 0; i < 2; i++) {
        float bx = x + w - pad - bw * (2 - i);
        DcTx(g, i ? L"›" : L"‹", Sc(20), 1, bx, y + Sc(8), bw, hh, L->ink, 1);
        DcHitAdd(s, bx, y + Sc(8), bw, hh, DA_CALNAV, i ? 1 : -1, ci);
    }
    static const WCHAR *wn[7] = { L"一", L"二", L"三", L"四", L"五", L"六", L"日" };
    float gx = x + pad * 0.6f, gw = w - pad * 1.2f, cwid = gw / 7.f, wy = y + Sc(8) + hh + Sc(2), wh = (float)Sc(20);
    for (int i = 0; i < 7; i++) DcTx(g, wn[i], Sc(11), 0, gx + i * cwid, wy, cwid, wh, i >= 5 ? red : L->sub, 1);
    float gy = wy + wh + Sc(2), chh = (y + h - Sc(10) - gy) / 6.f;
    int first = DaysFromCivil(y0, m0, 1), wd = (WeekdayOf(y0, m0, 1) + 6) % 7, base = first - wd;
    DcHitAdd(s, gx, gy, gw, chh * 6.f, DA_OPEN, DK_CAL, ci);
    for (int k = 0; k < 42; k++) {
        int yy, mm, dd; CivilFromDays(base + k, &yy, &mm, &dd);
        float cx = gx + (k % 7) * cwid, cy = gy + (k / 7) * chh, rr = (cwid < chh ? cwid : chh) * 0.5f - 1.f;
        BOOL inM = mm == m0, isT = base + k == today;
        if (isT) DcEll(g, acc, cx + cwid / 2 - rr, cy + chh / 2 - rr, rr * 2, rr * 2);
        wsprintfW(t, L"%d", dd);
        ARGB nc = isT ? ARGBC(255, 255, 255, 255) : (!inM ? (L->sub & 0x00FFFFFFu) | 0x50000000u : ((k % 7) >= 5 ? red : L->ink));
        DcTx(g, t, Sc(14), isT ? 1 : 0, cx, cy + chh * 0.06f, cwid, chh * 0.55f, nc, 1);
        CalSub(yy, mm, dd, sl, &hl);
        DcTx(g, sl, Sc(8), 0, cx, cy + chh * 0.58f, cwid, chh * 0.38f, isT ? ARGBC(230, 255, 255, 255) : (!inM ? (L->sub & 0x00FFFFFFu) | 0x40000000u : (hl ? red : L->sub)), 1);
        BOOL hasEv = FALSE; for (int e = 0; e < g_nev && !hasEv; e++) if (CalEvOnDay(&g_ev[e], base + k)) hasEv = TRUE;
        if (hasEv) DcEll(g, isT ? ARGBC(255, 255, 255, 255) : acc, cx + cwid / 2 - 2.f, cy + chh * 0.03f, 4.f, 4.f);
    }
}
static void DcDrawRes(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    ResU *u = &g_dcRes; WCHAR t[64], a[32], b[32];
    ARGB c1 = ARGBC(255, 10, 132, 255), c2 = ARGBC(255, 48, 209, 88), c3 = ARGBC(255, 255, 159, 10), tr = L->dark ? ARGBC(46, 255, 255, 255) : ARGBC(40, 0, 0, 0);
    int pad = Sc(14);
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_RES, ci);
    if (size == DS_S) {
        float r = (w < h ? w : h) / 2 - pad - Sc(3);
        DcRing(g, x + w / 2, y + h / 2 - Sc(6), r * 0.92f, (float)Sc(8), u->cpu / 100.f, tr, u->cpu > 85 ? ARGBC(255, 255, 69, 58) : c1);
        wsprintfW(t, L"%d%%", u->cpu);
        DcTx(g, t, (int)(r * 0.62f), 1, x, y + h / 2 - Sc(6) - r * 0.4f, w, r * 0.8f, L->ink, 1);
        DcTx(g, L"CPU", Sc(11), 1, x, y + h - pad - Sc(6), w, (float)Sc(18), L->sub, 1);
        return;
    }
    if (size == DS_M) {
        static const WCHAR *nm[3] = { L"CPU", L"内存", L"磁盘" };
        int v[3] = { u->cpu, u->mem, u->disk }; ARGB col[3] = { c1, c2, c3 };
        float rh = (h - pad * 2.f) / 3.f;
        for (int i = 0; i < 3; i++) {
            float ry = y + pad + i * rh;
            DcTx(g, nm[i], Sc(12), 1, x + pad, ry, Sc(44), rh, L->ink, 0);
            wsprintfW(t, L"%d%%", v[i]);
            DcTx(g, t, Sc(12), 1, x + w - pad - Sc(44), ry, (float)Sc(44), rh, L->ink, 2);
            float bx = x + pad + Sc(48), bw = w - pad * 2.f - Sc(48) - Sc(50), bh = (float)Sc(8);
            DcRR(g, tr, bx, ry + (rh - bh) / 2, bw, bh, bh / 2);
            DcRR(g, col[i], bx, ry + (rh - bh) / 2, bw * (v[i] < 0 ? 0 : v[i] > 100 ? 100 : v[i]) / 100.f, bh, bh / 2);
        }
        return;
    }
    /* large: three rings, history graph, capacities */
    static const WCHAR *nm[3] = { L"CPU", L"内存", L"磁盘" };
    int v[3] = { u->cpu, u->mem, u->disk }; ARGB col[3] = { c1, c2, c3 };
    float cwid = (w - pad * 2.f) / 3.f, r = cwid * 0.34f;
    for (int i = 0; i < 3; i++) {
        float cx = x + pad + cwid * i + cwid / 2, cy = y + pad + r + Sc(6);
        DcRing(g, cx, cy, r, (float)Sc(7), v[i] / 100.f, tr, v[i] > 90 ? ARGBC(255, 255, 69, 58) : col[i]);
        wsprintfW(t, L"%d%%", v[i]);
        DcTx(g, t, (int)(r * 0.62f), 1, cx - r, cy - r * 0.4f, r * 2, r * 0.8f, L->ink, 1);
        DcTx(g, nm[i], Sc(12), 1, cx - cwid / 2, cy + r + Sc(6), cwid, (float)Sc(18), L->ink, 1);
    }
    DcGB(u->memUsed, a); DcGB(u->memTot, b); wsprintfW(t, L"内存 %s / %s", a, b);
    float ty = y + pad + r * 2 + Sc(40);
    DcTx(g, t, Sc(11), 0, x + pad, ty, w - pad * 2.f, (float)Sc(18), L->sub, 0);
    DcGB(u->dFree, a); DcGB(u->dTot, b); wsprintfW(t, L"磁盘 可用 %s / %s", a, b);
    DcTx(g, t, Sc(11), 0, x + pad, ty + Sc(18), w - pad * 2.f, (float)Sc(18), L->sub, 0);
    float gy = ty + Sc(44);
    DcTx(g, L"CPU 近 60 秒", Sc(11), 1, x + pad, gy, w * 0.5f, (float)Sc(16), L->sub, 0);
    DcSpark(g, g_dcCpuH, DC_HIST, g_dcHead, x + pad, gy + Sc(18), w - pad * 2.f, y + h - pad - (gy + Sc(18)), 100.f, c1);
}
static void DcDrawNet(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    WCHAR a[40], b[40], t[64]; int pad = Sc(14);
    ARGB cd = ARGBC(255, 10, 132, 255), cu = ARGBC(255, 255, 159, 10);
    NetFmt(g_netRx, a, TRUE); NetFmt(g_netTx, b, TRUE);
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_NET, ci);
    float lw = size == DS_S ? w : w * 0.46f;
    DcTx(g, L"↓ 下载", Sc(11), 0, x + pad, y + h * 0.10f, lw - pad, h * 0.14f, cd, 0);
    DcTx(g, a, (int)(h * (size == DS_S ? 0.155f : 0.17f)), 1, x + pad, y + h * 0.24f, lw - pad * 1.2f, h * 0.22f, L->ink, 0);
    DcTx(g, L"↑ 上传", Sc(11), 0, x + pad, y + h * 0.54f, lw - pad, h * 0.14f, cu, 0);
    DcTx(g, b, (int)(h * (size == DS_S ? 0.155f : 0.17f)), 1, x + pad, y + h * 0.68f, lw - pad * 1.2f, h * 0.22f, L->ink, 0);
    if (size == DS_M) {
        float gx = x + lw + Sc(4), gw = x + w - pad - gx, gh = h * 0.46f;
        float mx = 1024.f; for (int i = 0; i < DC_HIST; i++) { if (g_dcDnH[i] > mx) mx = g_dcDnH[i]; if (g_dcUpH[i] > mx) mx = g_dcUpH[i]; }
        DcSpark(g, g_dcDnH, DC_HIST, g_dcHead, gx, y + pad, gw, gh, mx, cd);
        DcSpark(g, g_dcUpH, DC_HIST, g_dcHead, gx, y + pad, gw, gh, mx, cu);
        WCHAR d1[32], d2[32]; NetFmt((double)g_netDay[0], d1, FALSE); NetFmt((double)g_netDay[1], d2, FALSE);
        wsprintfW(t, L"今日 ↓%s  ↑%s", d1, d2);
        DcTx(g, t, Sc(10), 0, gx, y + pad + gh + Sc(10), gw + pad, (float)Sc(18), L->sub, 0);
    }
}
static void DcDrawBatt(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    int chg = 0, pct = SbBattery(&chg), pad = Sc(14); WCHAR t[96];
    SYSTEM_POWER_STATUS ps; BOOL have = GetSystemPowerStatus(&ps);
    ARGB gc = pct >= 0 && pct <= 20 && !chg ? ARGBC(255, 255, 69, 58) : (chg ? ARGBC(255, 48, 209, 88) : L->ink);
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_BATT, ci);
    float lw = size == DS_S ? w : w * 0.48f;
    if (pct < 0) { DcTx(g, L"未检测到电池", Sc(13), 1, x, y, w, h, L->sub, 1); return; }
    float bh = h * (size == DS_S ? 0.22f : 0.26f), bw = bh * 2.05f; if (bw > lw - pad * 2.f) { bw = lw - pad * 2.f; bh = bw / 2.05f; }
    MIcoBattery(g, x + (lw - bw) / 2, y + h * 0.16f, bw, bh, pct, chg != 0, DcK(gc));
    wsprintfW(t, L"%d%%", pct);
    DcTx(g, t, (int)(h * 0.26f), 1, x, y + h * 0.42f, lw, h * 0.30f, L->ink, 1);
    const WCHAR *st = !have ? L"" : (ps.ACLineStatus == 1 ? (chg ? L"正在充电" : L"已接通电源") : L"使用电池");
    DcTx(g, st, Sc(11), 0, x, y + h * 0.76f, lw, h * 0.16f, L->sub, 1);
    if (size == DS_M) {
        float rx = x + lw, rw = x + w - pad - rx, ry = y + h * 0.14f, lh = h * 0.17f; WCHAR a[32];
        DcRR(g, L->line, rx - Sc(4), y + pad, 1.f, h - pad * 2.f, 0.f);
        if (g_dcBt.have && g_dcBt.b.has_battery) {
            if (g_dcBt.b.health_percent) { wsprintfW(t, L"健康度  %lu%%", (unsigned long)g_dcBt.b.health_percent); DcTx(g, t, Sc(12), 1, rx + Sc(8), ry, rw, lh, L->ink, 0); }
            if (g_dcBt.b.has_full_charge_capacity) { BattWh(a, g_dcBt.b.full_charge_capacity_mWh); wsprintfW(t, L"满充  %s", a); DcTx(g, t, Sc(11), 0, rx + Sc(8), ry + lh, rw, lh, L->sub, 0); }
            if (g_dcBt.b.has_design_capacity) { BattWh(a, g_dcBt.b.design_capacity_mWh); wsprintfW(t, L"设计  %s", a); DcTx(g, t, Sc(11), 0, rx + Sc(8), ry + lh * 2, rw, lh, L->sub, 0); }
            if (g_dcBt.b.has_cycle_count) { wsprintfW(t, L"循环  %lu 次", (unsigned long)g_dcBt.b.cycle_count); DcTx(g, t, Sc(11), 0, rx + Sc(8), ry + lh * 3, rw, lh, L->sub, 0); }
        } else DcTx(g, L"读取电池信息…", Sc(11), 0, rx + Sc(8), ry, rw, lh, L->sub, 0);
        if (have && ps.BatteryLifeTime != (DWORD)-1 && ps.ACLineStatus != 1) { wsprintfW(t, L"剩余 %lu 小时 %lu 分", ps.BatteryLifeTime / 3600, (ps.BatteryLifeTime % 3600) / 60); DcTx(g, t, Sc(10), 0, rx + Sc(8), y + h - pad - Sc(14), rw, (float)Sc(16), L->sub, 0); }
    }
}
static void DcDrawPower(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    static const WCHAR *nm[4] = { L"关机", L"重启", L"睡眠", L"锁屏" };
    static const int act[4] = { 0, 1, 3, 2 };
    if (size == DS_S) {
        float gs = (w < h ? w : h) * 0.34f;
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_POWER, ci);
        DrawPowerActionGlyph(g, x + (w - gs) / 2, y + h * 0.26f, gs, 0, DcK(ARGBC(255, 255, 69, 58)));
        DcTx(g, L"电源", Sc(12), 1, x, y + h * 0.70f, w, h * 0.18f, L->sub, 1);
        return;
    }
    float pad = (float)Sc(12), bw = (w - pad * 2.f - Sc(8) * 3) / 4.f;
    for (int k = 0; k < 4; k++) {
        float bx = x + pad + k * (bw + Sc(8)), by = y + pad, bh = h - pad * 2.f;
        BOOL armed = s->armAct == k + 1 && GetTickCount() - s->armT < 3000;
        BOOL hot = s->hover == 100 + k;
        DcRR(g, armed ? ARGBC(255, 255, 69, 58) : (hot ? (L->dark ? ARGBC(70, 255, 255, 255) : ARGBC(46, 0, 0, 0)) : (L->dark ? ARGBC(36, 255, 255, 255) : ARGBC(24, 0, 0, 0))), bx, by, bw, bh, (float)Sc(14));
        float gs = bw * 0.34f; ARGB c = armed ? ARGBC(255, 255, 255, 255) : L->ink;
        DrawPowerActionGlyph(g, bx + (bw - gs) / 2, by + bh * 0.20f, gs, act[k], DcK(c));
        DcTx(g, armed ? L"再点确认" : nm[k], Sc(armed ? 10 : 12), 1, bx, by + bh * 0.62f, bw, bh * 0.26f, c, 1);
        DcHitAdd(s, bx, by, bw, bh, DA_POWER, k, ci);
    }
}
static void DcDrawDesk(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    (void)size;
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_DESK, ci);
    float sw2 = w * 0.46f, sh2 = sw2 * 0.66f, sx = x + (w - sw2) / 2, sy = y + h * 0.20f;
    StrokeRR(g, DcK(L->ink), (float)Sc(2), sx, sy, sw2, sh2, (float)Sc(5));
    DcLn(g, L->ink, (float)Sc(2), x + w / 2 - sw2 * 0.22f, sy + sh2 + Sc(6), x + w / 2 + sw2 * 0.22f, sy + sh2 + Sc(6));
    if (g_deskActive) { DcRR(g, L->acc, sx + sw2 * 0.18f, sy + sh2 * 0.22f, sw2 * 0.64f, sh2 * 0.56f, (float)Sc(3)); }
    DcTx(g, g_deskActive ? L"恢复窗口" : L"返回桌面", Sc(12), 1, x, y + h * 0.70f, w, h * 0.18f, L->ink, 1);
}
static void DcDrawHic(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    (void)size;
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_HIC, ci);
    MIcoHic(g, x + w / 2, y + h * 0.40f, (w < h ? w : h) * 0.46f, DcK(L->ink));
    DcTx(g, DesktopIconsHidden() ? L"显示图标" : L"隐藏图标", Sc(12), 1, x, y + h * 0.70f, w, h * 0.18f, L->ink, 1);
}
/* media control: cover, title / artist, previous / play / next (and the progress line on the larger sizes); a click elsewhere opens the full pop-up */
static void DcDrawMedia(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    g_mdCardTick = GetTickCount() | 1; MdEnsure();
    MdInfo m; BOOL have = MdSnap(&m);
    float pad = (float)Sc(12);
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_MEDIA, ci);
    float cs = size == DS_S ? w - 2 * pad : size == DS_M ? h - 2 * pad : w - 2 * pad;
    if (size == DS_L && cs > h * 0.5f) cs = h * 0.5f;
    float cx0 = size == DS_L ? x + (w - cs) / 2 : x + pad, cy0 = y + pad;
    if (size == DS_S) { cs = (w < h ? w : h) - 2 * pad; cx0 = x + (w - cs) / 2; }
    if (have && MdHasCover()) MdDrawCover(g, cx0, cy0, cs, cs * 0.16f);
    else { DcRR(g, L->dark ? ARGBC(60, 255, 255, 255) : ARGBC(34, 0, 0, 0), cx0, cy0, cs, cs, cs * 0.16f); MIcoMedia(g, cx0 + cs / 2, cy0 + cs / 2, cs * 0.5f, DcK(L->sub)); }
    ARGB ink = have ? L->ink : L->sub;
    if (size == DS_S) {   /* a play button over the corner of the cover */
        float r = (float)Sc(15), bx = cx0 + cs - r * 1.2f, by = cy0 + cs - r * 1.2f;
        DcRR(g, DcK(ARGBC(215, 20, 22, 28)), bx - r, by - r, r * 2, r * 2, r);
        MdGlyph(g, m.status == 4 ? 1 : 0, bx, by, r * 1.1f, DcK(ARGBC(255, 255, 255, 255)));
        DcHitAdd(s, bx - r, by - r, r * 2, r * 2, DA_MD, 0, ci);
        return;
    }
    float tx = size == DS_M ? cx0 + cs + pad : x + pad, tw = size == DS_M ? x + w - tx - pad : w - 2 * pad, ty = size == DS_M ? y + pad : cy0 + cs + (float)Sc(8);
    DcTx(g, have && m.title[0] ? m.title : L"没有正在播放", Sc(size == DS_M ? 14 : 16), 1, tx, ty, tw, (float)Sc(22), have ? L->ink : L->sub, size == DS_L ? 1 : 0);
    DcTx(g, m.artist[0] ? m.artist : (have ? L"" : L"打开音乐或视频"), Sc(12), 0, tx, ty + (float)Sc(22), tw, (float)Sc(20), L->sub, size == DS_L ? 1 : 0);
    float by = size == DS_M ? y + h - pad - (float)Sc(34) : y + h - pad - (float)Sc(40);
    if (size == DS_L && m.dur > 0) {   /* progress line */
        float py = by - (float)Sc(22), pw = w - 2 * pad; double fr = (double)m.pos / (double)m.dur; if (fr > 1) fr = 1;
        DcRR(g, L->dark ? ARGBC(60, 255, 255, 255) : ARGBC(40, 0, 0, 0), x + pad, py, pw, (float)Sc(5), (float)Sc(2.5f));
        DcRR(g, L->ink, x + pad, py, (float)(pw * fr), (float)Sc(5), (float)Sc(2.5f));
    }
    float step = size == DS_M ? tw / 3.f : (w - 2 * pad) / 3.f, bx0 = size == DS_M ? tx : x + pad, gs = (float)Sc(size == DS_M ? 20 : 24);
    int ids[3] = { 3, m.status == 4 ? 1 : 0, 2 }, acts[3] = { 2, 0, 1 };
    for (int k = 0; k < 3; k++) {
        float bx = bx0 + step * (k + 0.5f), bh = (float)Sc(34);
        MdGlyph(g, ids[k], bx, by + bh / 2, k == 1 ? gs * 1.15f : gs, DcK(ink));
        DcHitAdd(s, bx - step / 2, by, step, bh, DA_MD, acts[k], ci);
    }
}
/* timetable: today's lessons, or the whole week */
typedef struct { int s, e, color, fcol; WCHAR name[32], room[24]; } DcLesson;
static int DcTtToday(DcLesson *o, int max, int dayOff) {
    TtLoad();
    int t = TodayDays() + dayOff, ymd = DaysToYmd(t), wd = (WeekdayOf(ymd / 10000, ymd / 100 % 100, ymd % 100) + 6) % 7, wk = TtWeekOf(t), n = 0;
    for (int i = 0; i < g_ntt && n < max; i++) {
        TtCourse *c = &g_tt[i];
        if (c->day != wd || !TtActive(c, wk)) continue;
        int s1, e1, s2, e2; TtPeriodTime(c->p1, &s1, &e1); TtPeriodTime(c->p2, &s2, &e2);
        o[n].s = s1; o[n].e = e2; o[n].color = c->color; o[n].fcol = c->fcol; lstrcpynW(o[n].name, c->name, 32); lstrcpynW(o[n].room, c->room, 24); n++;
    }
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (o[b].s < o[a].s) { DcLesson q = o[a]; o[a] = o[b]; o[b] = q; }
    return n;
}
static ARGB DcOnColor(COLORREF c, int fcol) {
    if (fcol >= 0) return ARGBC(255, GetRValue(fcol), GetGValue(fcol), GetBValue(fcol));
    return (299 * GetRValue(c) + 587 * GetGValue(c) + 114 * GetBValue(c)) / 1000 < 150 ? ARGBC(255, 255, 255, 255) : ARGBC(255, 30, 32, 40);
}
static void DcDrawTt(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    WCHAR t[96], a[16], b[16]; int pad = Sc(14);
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_TT, ci);
    SYSTEMTIME st; GetLocalTime(&st);
    TtLoad();
    int wk = TtWeekOf(TodayDays());
    if (size == DS_XL) {   /* the week */
        BOOL wkend = FALSE; for (int i = 0; i < g_ntt; i++) if (g_tt[i].day >= 5 && TtActive(&g_tt[i], wk)) wkend = TRUE;
        int days = wkend ? 7 : 5, np = TtPeriods(), todayCol = (st.wDayOfWeek + 6) % 7;
        static const WCHAR *dn[7] = { L"周一", L"周二", L"周三", L"周四", L"周五", L"周六", L"周日" };
        wsprintfW(t, L"第 %d 周", wk);
        DcTx(g, t, Sc(15), 1, x + pad, y + Sc(8), w * 0.5f, (float)Sc(26), L->ink, 0);
        float lx = x + pad + Sc(18), gw = (x + w - pad - lx) / days, gy = y + Sc(40) + Sc(22), gh = y + h - pad - gy, rh = gh / np;
        for (int d = 0; d < days; d++) {
            if (d == todayCol) DcRR(g, (L->acc & 0x00FFFFFFu) | 0x30000000u, lx + d * gw + 1, y + Sc(38), gw - 2, h - Sc(38) - pad + Sc(4), (float)Sc(8));
            DcTx(g, dn[d], Sc(11), d == todayCol ? 1 : 0, lx + d * gw, y + Sc(40), gw, (float)Sc(20), d == todayCol ? L->acc : L->sub, 1);
        }
        for (int p = 0; p < np; p++) { wsprintfW(t, L"%d", p + 1); DcTx(g, t, Sc(9), 0, x + pad - Sc(4), gy + p * rh, (float)Sc(22), rh, L->sub, 1); }
        for (int i = 0; i < g_ntt; i++) {
            TtCourse *c = &g_tt[i];
            if (!TtActive(c, wk) || c->day >= days || c->p1 > c->p2 || c->p1 >= np) continue;
            int p2 = c->p2 >= np ? np - 1 : c->p2;
            float bx = lx + c->day * gw + 2, by = gy + c->p1 * rh + 1, bw = gw - 4, bh = (p2 - c->p1 + 1) * rh - 2;
            ARGB cc = ARGBC(255, GetRValue(c->color), GetGValue(c->color), GetBValue(c->color));
            DcRR(g, cc, bx, by, bw, bh, (float)Sc(6));
            ARGB fc = DcOnColor(c->color, c->fcol); WCHAR nm[40];
            DcFit(g, c->name, DcFont(Sc(10), 1), bw - Sc(6), nm, 40);
            DcTx(g, nm, Sc(10), 1, bx + Sc(3), by + Sc(2), bw - Sc(4), (float)Sc(16), fc, 0);
            if (c->room[0] && bh > Sc(34)) { DcFit(g, c->room, DcFont(Sc(9), 0), bw - Sc(6), nm, 40); DcTx(g, nm, Sc(9), 0, bx + Sc(3), by + Sc(17), bw - Sc(4), (float)Sc(14), (fc & 0x00FFFFFFu) | 0xC8000000u, 0); }
        }
        return;
    }
    DcLesson ls[12]; int n = DcTtToday(ls, 12, 0), nowM = st.wHour * 60 + st.wMinute;
    wsprintfW(t, L"今天 · %s", g_dcWd[st.wDayOfWeek % 7]);
    DcTx(g, t, Sc(14), 1, x + pad, y + Sc(8), w * 0.6f, (float)Sc(24), L->ink, 0);
    wsprintfW(t, L"第 %d 周", wk);
    DcTx(g, t, Sc(11), 0, x + w - pad - Sc(90), y + Sc(10), (float)Sc(90), (float)Sc(20), L->sub, 2);
    int maxRows = size == DS_M ? 3 : 7;
    if (n == 0) { DcTx(g, L"今天没有课", Sc(14), 0, x, y + h * 0.4f, w, h * 0.2f, L->sub, 1); return; }
    float ry = y + Sc(38), rh = (y + h - pad - ry) / (float)(size == DS_M ? 3 : 7);
    int nxt = -1; for (int i = 0; i < n; i++) if (ls[i].e > nowM) { nxt = i; break; }
    for (int i = 0; i < n && i < maxRows; i++) {
        float yy = ry + i * rh; BOOL cur = ls[i].s <= nowM && nowM < ls[i].e, nx = i == nxt && !cur;
        ARGB cc = ARGBC(255, GetRValue(ls[i].color), GetGValue(ls[i].color), GetBValue(ls[i].color));
        if (cur) DcRR(g, (cc & 0x00FFFFFFu) | 0x30000000u, x + Sc(8), yy, w - Sc(16), rh - Sc(3), (float)Sc(8));
        DcRR(g, cc, x + pad, yy + rh * 0.14f, 4.f, rh * 0.62f, 2.f);
        DcFmtMin(ls[i].s, a); DcFmtMin(ls[i].e, b);
        WCHAR nm[48]; DcFit(g, ls[i].name, DcFont(Sc(13), 1), w - pad * 2.f - Sc(20) - (size == DS_M ? Sc(60) : 0), nm, 48);
        DcTx(g, nm, Sc(13), 1, x + pad + Sc(12), yy, w - pad * 2.f, rh * 0.5f, L->ink, 0);
        wsprintfW(t, L"%s – %s  %s", a, b, ls[i].room);
        DcTx(g, t, Sc(10), 0, x + pad + Sc(12), yy + rh * 0.46f, w - pad * 2.f - Sc(12), rh * 0.4f, L->sub, 0);
        if (cur || nx) DcTx(g, cur ? L"进行中" : L"下一节", Sc(10), 1, x + w - pad - Sc(56), yy + rh * 0.1f, (float)Sc(56), rh * 0.4f, cur ? L->acc : L->sub, 2);
    }
}
static void DcSnippet(const WCHAR *src, int max, WCHAR *out) {
    int n = 0;
    if (!src) { out[0] = 0; return; }
    for (; *src && n < max; src++) { if (*src == L'\r' || *src == L'\n' || *src == L'\t') { if (n && out[n - 1] != L' ') out[n++] = L' '; } else out[n++] = *src; }
    if (*src && n > 1) { out[n - 1] = L'…'; }
    out[n] = 0;
}
static void DcDrawNote(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    NotesLoad();
    int pad = Sc(14), idx[4], no = 0, want = size == DS_S ? 1 : size == DS_M ? 2 : 4;
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_NOTE, ci);
    for (int i = 0; i < g_nNotes; i++) {   /* newest first */
        int pos = no; while (pos > 0 && CompareFileTime(&g_notes[i].ft, &g_notes[idx[pos - 1]].ft) > 0) pos--;
        if (pos >= 4) continue;
        for (int q = (no < 4 ? no : 3); q > pos; q--) idx[q] = idx[q - 1];
        idx[pos] = i; if (no < 4) no++;
    }
    ARGB yel = ARGBC(255, 255, 204, 0);
    DcTx(g, L"速记", Sc(12), 1, x + pad, y + Sc(8), w * 0.5f, (float)Sc(20), yel, 0);
    if (no == 0) { DcTx(g, L"还没有速记，点一下新建", Sc(12), 0, x + pad, y + h * 0.4f, w - pad * 2.f, h * 0.3f, L->sub, 1); return; }
    float ry = y + Sc(32), rh = (y + h - pad - ry) / (float)want;
    for (int i = 0; i < no && i < want; i++) {
        Note *nt = &g_notes[idx[i]]; WCHAR sn[160], tt[80];
        int cpl = (int)((w - pad * 2.f) / (Sc(12) * 0.95f)); if (cpl < 6) cpl = 6;
        int lines = size == DS_S ? 3 : size == DS_M ? 2 : 2;
        DcFit(g, nt->title, DcFont(Sc(13), 1), w - pad * 2.f, tt, 80);
        DcTx(g, tt, Sc(13), 1, x + pad, ry + i * rh, w - pad * 2.f, (float)Sc(20), L->ink, 0);
        DcSnippet(nt->txt, cpl * lines, sn);
        DcTx(g, sn, Sc(11), 0, x + pad, ry + i * rh + Sc(20), w - pad * 2.f, rh - Sc(22), L->sub, 0);
        if (i + 1 < want && i + 1 < no) DcRR(g, L->line, x + pad, ry + (i + 1) * rh - Sc(2), w - pad * 2.f, 1.f, 0.f);
    }
}
static void DcDrawTodo(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    DcToolEnsure();
    int pad = Sc(14), n = g_dcTool.nT, done = 0; WCHAR t[64];
    for (int i = 0; i < n; i++) if (g_dcTool.done[i]) done++;
    ARGB grn = ARGBC(255, 48, 209, 88);
    DcTx(g, L"待办", Sc(14), 1, x + pad, y + Sc(8), w * 0.4f, (float)Sc(24), L->ink, 0);
    wsprintfW(t, L"%d / %d", done, n);
    DcTx(g, t, Sc(11), 0, x + w - pad - Sc(90) - Sc(30), y + Sc(11), (float)Sc(90), (float)Sc(20), L->sub, 2);
    float ab = (float)Sc(26), ax = x + w - pad - ab, ay = y + Sc(8);
    DcRR(g, (L->acc & 0x00FFFFFFu) | 0x38000000u, ax, ay, ab, ab, ab / 2);
    DcTx(g, L"+", Sc(18), 1, ax, ay - Sc(1), ab, ab, L->acc, 1);
    DcHitAdd(s, ax, ay, ab, ab, DA_TODOADD, 0, ci);
    int rows = size == DS_M ? 3 : 8;
    float ry = y + Sc(40), rh = (y + h - pad - ry) / (float)rows;
    if (n == 0) { DcTx(g, L"没有待办，点右上角 + 添加", Sc(12), 0, x, y + h * 0.45f, w, h * 0.2f, L->sub, 1); return; }
    int shown = 0;
    for (int i = 0; i < n && shown < rows; i++) {
        if (g_dcTool.done[i] && done < n && n - done >= rows) continue;   /* with many items the open ones come first */
        float yy = ry + shown * rh, cs = (float)Sc(18), cy = yy + (rh - cs) / 2;
        if (g_dcTool.done[i]) { DcEll(g, grn, x + pad, cy, cs, cs); DcLn(g, ARGBC(255, 255, 255, 255), 1.8f, x + pad + cs * 0.27f, cy + cs * 0.52f, x + pad + cs * 0.44f, cy + cs * 0.70f); DcLn(g, ARGBC(255, 255, 255, 255), 1.8f, x + pad + cs * 0.44f, cy + cs * 0.70f, x + pad + cs * 0.76f, cy + cs * 0.32f); }
        else DcRing(g, x + pad + cs / 2, cy + cs / 2, cs / 2 - 1.f, 1.8f, 0.f, L->sub, L->sub);
        WCHAR tx[100]; GpFont *f = DcFont(Sc(13), 0);
        DcFit(g, g_dcTool.todo[i], f, w - pad * 2.f - cs - Sc(10), tx, 100);
        DcTx(g, tx, Sc(13), 0, x + pad + cs + Sc(10), yy, w - pad * 2.f - cs - Sc(10), rh, g_dcTool.done[i] ? L->sub : L->ink, 0);
        if (g_dcTool.done[i]) { float tw = TextWidth(g, tx, f); DcLn(g, L->sub, 1.2f, x + pad + cs + Sc(10), yy + rh / 2, x + pad + cs + Sc(10) + tw, yy + rh / 2); }
        DcHitAdd(s, x + pad, yy, w - pad * 2.f, rh, DA_TODO, i, ci);
        shown++;
    }
}
static void DcRender(DcSlot *s, BOOL present); static void DcSlotLayout(DcSlot *s, BOOL show); static void DcSlotKill(DcSlot *s); static int DcHitAt(DcSlot *s, int x, int y); static void DcSaveSlots(void);
#include "desk_cards_t.inc"
#include "photo_dev.inc"
#include "box.inc"
static void DcDrawWeather(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_WEATHER, ci);
    if (!s->cid[ci]) s->cid[ci] = DcNewCid();
    int v = size == DS_T ? 0 : size == DS_S ? 1 : size == DS_M ? 2 : 3;
    BOOL darkFace = (L->ink & 0x00FFFFFFu) > 0x00808080u;   /* light ink = dark card */
    WxSlotPush(WxCardCity(s->cid[ci]));   /* v2.9.8: every card shows its own city */
    WxFace(g, v, x, y, w, h, DcK(L->ink), DcK(L->sub), DcK(L->line), darkFace);
    WxSlotPop();
}
static BOOL WxCardUsed(void) { return g_dcShown && DcHas(DK_WEATHER); }
static void WxCardsRedraw(void) {
    if (!g_dcShown) return;
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *s = &g_dcs[i];
        if (!s->used || !s->hw || s->drag || s->ta) continue;
        for (int c = 0; c < s->n; c++) if (s->kind[c] == DK_WEATHER) { DcRender(s, TRUE); break; }
    }
}
static void DcDrawKind(DcSlot *s, int ci, int kind, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    int vn = DcVarN(kind, size), vr = (ci >= 0 && ci < DC_PER) ? s->var[ci] : 0;
    if (vr >= vn) vr = 0;
    if (kind == DK_WEATHER) { DcDrawWeather(s, ci, size, x, y, w, h, L, g); return; }
    if (size == DS_T && kind < DK_PHOTO) { DcDrawT(s, ci, kind, vr, x, y, w, h, L, g);   /* v2.9.7+: photo / devices / custom / box draw their own 2x1 */ if (vn > 1) DcVarDots(s, ci, vn, vr, x, y, w, h, L, g); return; }
    if (vr == 1 && kind == DK_CLOCK) { DcDrawClockDig(s, ci, size, x, y, w, h, L, g); DcVarDots(s, ci, vn, vr, x, y, w, h, L, g); return; }
    if (vr == 1 && kind == DK_RES && size == DS_S) { DcDrawResRings(s, ci, size, x, y, w, h, L, g); DcVarDots(s, ci, vn, vr, x, y, w, h, L, g); return; }
    if (vr == 1 && kind == DK_NET && size == DS_S) { DcDrawNetAlt(s, ci, size, x, y, w, h, L, g); DcVarDots(s, ci, vn, vr, x, y, w, h, L, g); return; }
    switch (kind) {
    case DK_CLOCK: DcDrawClock(s, ci, size, x, y, w, h, L, g); break;
    case DK_CAL: DcDrawCal(s, ci, size, x, y, w, h, L, g); break;
    case DK_RES: DcDrawRes(s, ci, size, x, y, w, h, L, g); break;
    case DK_NET: DcDrawNet(s, ci, size, x, y, w, h, L, g); break;
    case DK_BATT: DcDrawBatt(s, ci, size, x, y, w, h, L, g); break;
    case DK_POWER: DcDrawPower(s, ci, size, x, y, w, h, L, g); break;
    case DK_DESK: DcDrawDesk(s, ci, size, x, y, w, h, L, g); break;
    case DK_HIC: DcDrawHic(s, ci, size, x, y, w, h, L, g); break;
    case DK_TT: DcDrawTt(s, ci, size, x, y, w, h, L, g); break;
    case DK_NOTE: DcDrawNote(s, ci, size, x, y, w, h, L, g); break;
    case DK_TODO: DcDrawTodo(s, ci, size, x, y, w, h, L, g); break;
    case DK_MEDIA: DcDrawMedia(s, ci, size, x, y, w, h, L, g); break;
    case DK_PHOTO: DcDrawPhoto(s, ci, size, x, y, w, h, L, g); break;
    case DK_DEV: DcDrawDev(s, ci, size, x, y, w, h, L, g); break;
    case DK_CUST: DcDrawCust(s, ci, size, x, y, w, h, L, g); break;
    case DK_BOX: DcDrawBox(s, ci, size, x, y, w, h, L, g); break;
    }
    if (vn > 1) DcVarDots(s, ci, vn, vr, x, y, w, h, L, g);
}

/* ---------- rendering ---------- */
static DcGeo g_dcG; static BOOL g_dcGOk;
static LRESULT CALLBACK DcProc(HWND h, UINT m, WPARAM w, LPARAM l);
static void DcTick(void);
static void DcApplyHook(void);
static void DcSlotKill(DcSlot *s);

static void DcDrawContent(DcSlot *s, GpGraphics *g, float x, float y, float cw, float ch, const DcLook *L) {
    s->nh = 0;
    if (s->mode == 1 && s->n > 1) {
        int pos[DC_PER][4], bc, br, pad = DcPad(s), unit = g_dcG.unit, gap = g_dcG.gap;
        DcBoardLay(s, pos, &bc, &br);
        for (int i = 0; i < s->n; i++) {
            float bx = x + pad + pos[i][0] * unit, by = y + pad + pos[i][1] * unit, bw = (float)(pos[i][2] * unit - gap), bh = (float)(pos[i][3] * unit - gap);
            DcRR(g, (L->line & 0x00FFFFFFu) | 0x1C000000u, bx, by, bw, bh, (float)Sc(g_dcRad > 6 ? g_dcRad - 6 : 6));
            DcDrawKind(s, i, s->kind[i], s->csz[i], bx, by, bw, bh, L, g);
        }
        return;
    }
    DWORD now = GetTickCount();
    if (s->slideT && s->n > 1 && now - s->slideT < 220) {
        float t = (now - s->slideT) / 220.f, e = 1.f - (1.f - t) * (1.f - t), off = (float)Sc(26) * s->slideDir;
        g_dcAk = 1.f - e;
        GdipTranslateWorldTransform(g, 0, -off * e, 0);
        DcDrawKind(s, s->prevTop, s->kind[s->prevTop], s->size, x, y, cw, ch, L, g);
        GdipResetWorldTransform(g);
        s->nh = 0;
        g_dcAk = e;
        GdipTranslateWorldTransform(g, 0, off * (1.f - e), 0);
        DcDrawKind(s, s->top, s->kind[s->top], s->size, x, y, cw, ch, L, g);
        GdipResetWorldTransform(g);
        g_dcAk = 1.f;
    } else DcDrawKind(s, s->top, s->kind[s->top], s->size, x, y, cw, ch, L, g);
    if (s->n > 1) {   /* page dots on the right edge */
        float d = (float)Sc(5), gp = (float)Sc(4), tot = s->n * d + (s->n - 1) * gp, dx = x + cw - Sc(10), dy = y + (ch - tot) / 2;
        for (int i = 0; i < s->n; i++) DcEll(g, i == s->top ? L->ink : (L->sub & 0x00FFFFFFu) | 0x55000000u, dx, dy + i * (d + gp), d, d);
    }
}
static void DcRender(DcSlot *s, BOOL present) {
    if (!s->cv.g || !s->hw) return;
    GpGraphics *g = s->cv.g; DcLook L; DcLookOf(s, &L);
    int sh = Sc(DC_SH);
    float x = (float)sh, y = (float)sh, w = (float)s->cw, h = (float)s->ch, rad = (float)Sc(g_dcRad);
    GdipGraphicsClear(g, 0);
    {   /* soft shadow, only outside the card (the glass is see-through) */
        GpPath *cp = NULL;
        if (GdipCreatePath(0, &cp) == 0 && cp) {
            DrawRoundRectPath(cp, x, y, w, h, rad);
            GdipSetClipPath(g, cp, 0);
            GdipResetClip(g);
            GdipSetClipRect(g, 0, 0, (REAL)s->cv.w, (REAL)s->cv.h2, 0);
            GdipSetClipPath(g, cp, 4);
            for (int i = 1; i <= 6; i++) { float gr = (float)i * sh / 7.f; int al = (s->drag && s->moved ? 18 : 14) - i * 2; FillRR(g, ARGBC(al < 2 ? 2 : al, 0, 0, 0), x - gr, y - gr + sh / 4.f, w + gr * 2, h + gr * 2, rad + gr); }
            GdipResetClip(g);
            GdipDeletePath(cp);
        }
    }
    float op = L.op / 100.f; BOOL done = FALSE;
    if (L.mat == 0 && !EcoActive()) {
        Canvas *tx = DcTexGet(&g_dcG, L.blur, L.dark);
        if (tx && tx->surf) {
            FrostSnap fs; ZeroMemory(&fs, sizeof fs); fs.gp = tx->surf; fs.w = tx->w; fs.h = tx->h2; fs.bits = tx->bits; fs.lg = LgOn(GS_CARD);
            float sx = (float)(s->px - g_dcG.mon.left) / g_dcWs, sy = (float)(s->py - g_dcG.mon.top) / g_dcWs, sw = w / g_dcWs, shh = h / g_dcWs;
            if (sx < 0) sx = 0; if (sy < 0) sy = 0;
            if (sx + sw > tx->w) sx = tx->w - sw; if (sy + shh > tx->h2) sy = tx->h2 - shh;
            if (sx < 0) sx = 0; if (sy < 0) sy = 0;
            FrostSnapPaintSub(g, &fs, x, y, w, h, rad, op, sx, sy, sw, shh);
            done = TRUE;
        }
    }
    if (!done) {
        ARGB c = L.mat == 1 ? L.solid : (L.dark ? ARGBC(255, 44, 46, 54) : ARGBC(255, 246, 247, 251));
        FillRR(g, (c & 0x00FFFFFFu) | ((ARGB)(255 * L.op / 100) << 24), x, y, w, h, rad);
    }
    if (L.tint) FillRR(g, L.tint, x, y, w, h, rad);   /* the widget theme colour over the glass */
    StrokeRR(g, L.line, 1.f, x, y, w, h, rad);
    {   /* content is clipped to the rounded card (sliding pages stay inside) */
        GpPath *cp = NULL;
        if (GdipCreatePath(0, &cp) == 0 && cp) { DrawRoundRectPath(cp, x, y, w, h, rad); GdipSetClipPath(g, cp, 0); GdipDeletePath(cp); }
        DcDrawContent(s, g, x, y, w, h, &L);
        GdipResetClip(g);
    }
    if (s->dvOn) {   /* v4.0.0: 拖拽到这张卡片上——叠放 / 组合示意 */
        float qx = x, qy = y, qw = w, qh = h, qr = (float)Sc(14);
        const WCHAR *lbl = L"组合";
        if (s->dvSide == 0) { qx = x + Sc(7); qy = y + Sc(7); qw = w - Sc(14); qh = h - Sc(14); lbl = L"叠放"; }
        else if (s->dvSide == 1) { qw = w / 2.f; lbl = L"组合到左侧"; }
        else if (s->dvSide == 2) { qx = x + w / 2.f; qw = w / 2.f; lbl = L"组合到右侧"; }
        else if (s->dvSide == 3) { qh = h / 2.f; lbl = L"组合到上侧"; }
        else { qy = y + h / 2.f; qh = h / 2.f; lbl = L"组合到下侧"; }
        DcRR(g, ARGBC(150, 10, 132, 255), qx, qy, qw, qh, qr);
        StrokeRR(g, ARGBC(210, 255, 255, 255), 1.4f, qx, qy, qw, qh, qr);
        DcTx(g, lbl, Sc(13), 1, qx, qy, qw, qh, ARGBC(255, 255, 255, 255), 1);
    }
    s->lastDraw = GetTickCount();
    if (present) CanvasPresentA(&s->cv, s->hw, s->px - sh, s->py - sh, (s->drag && s->moved) ? 236 : 255);
}
static void DcSlotLayout(DcSlot *s, BOOL show) {
    int x, y, w, h, sh = Sc(DC_SH);
    if (!g_dcShown) return;
    DcOuterRect(&g_dcG, s, s->col, s->row, &x, &y, &w, &h);
    if (!s->hw) {
        s->hw = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, DC_CLS, L"", WS_POPUP, x, y, 8, 8, NULL, NULL, g_inst, NULL);
        if (!s->hw) return;
        SetWindowLongPtrW(s->hw, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s->cv.g || s->cw != w || s->ch != h || s->cv.w != w + 2 * sh || s->cv.h2 != h + 2 * sh) {
        CanvasFree(&s->cv);
        if (!CanvasNew(&s->cv, w + 2 * sh, h + 2 * sh)) return;
    }
    s->cw = w; s->ch = h;
    if (s->fw > 0 || s->fh > 0) {   /* v3.3.1: 任意尺寸：以拖拽得到的宽高为准，位置仍按网格锚点 */
        int nw = s->fw > 0 ? s->fw : w, nh = s->fh > 0 ? s->fh : h;
        if (nw != w || nh != h) {
            w = nw; h = nh;
            if (s->cv.g && (s->cv.w != w + 2 * sh || s->cv.h2 != h + 2 * sh)) { CanvasFree(&s->cv); if (!CanvasNew(&s->cv, w + 2 * sh, h + 2 * sh)) return; }
            s->cw = w; s->ch = h;
        }
    }
    if (!s->ta && !s->drag) { s->px = x; s->py = y; }
    DcRender(s, TRUE);
    if (show && !IsWindowVisible(s->hw)) ShowWindow(s->hw, SW_SHOWNA);
}
static void DcLayoutAll(void) {
    DcGeoGet(&g_dcG); g_dcGOk = TRUE; g_dcLastDpi = g_dpi; g_dcWorkLast = g_dcG.work;
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *s = &g_dcs[i]; if (!s->used) continue;
        int cw, ch; DcSpan(s, &cw, &ch);
        if (s->col == DC_UNPLACED || s->row == DC_UNPLACED) { int c0 = 0, r0 = 0; DcPlaceDefault(&g_dcG, s, cw, ch, &c0, &r0); s->col = c0; s->row = r0; }
        DcClampCell(&g_dcG, s, &s->col, &s->row);
        if (!DcFree(&g_dcG, s, s->col, s->row, cw, ch)) { int c, r; if (DcFindFree(&g_dcG, s, s->col, s->row, cw, ch, &c, &r)) { s->col = c; s->row = r; } }
        s->ta = 0; s->drag = 0;
        DcSlotLayout(s, TRUE);
    }
}
static HWND DcHost(void) { HWND lv = DesktopListView(), dv = lv ? GetParent(lv) : NULL; return dv ? GetParent(dv) : NULL; }
static void DcZFix(BOOL force) {
    HWND host = DcHost(); if (!host) return;
    HWND above = GetWindow(host, GW_HWNDPREV); BOOL ours = FALSE;
    for (int i = 0; i < DC_SLOTS; i++) if (g_dcs[i].used && g_dcs[i].hw && g_dcs[i].hw == above) ours = TRUE;
    if (ours && !force) return;
    HWND anchor = above;
    if (!anchor || (GetWindowLongPtrW(anchor, GWL_EXSTYLE) & WS_EX_TOPMOST)) anchor = HWND_NOTOPMOST;
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *s = &g_dcs[i]; if (!s->used || !s->hw) continue;
        if (s->hw == anchor) continue;
        SetWindowPos(s->hw, anchor, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        anchor = s->hw;
    }
}

/* ---------- structure changes ---------- */
static void DcSlotKill(DcSlot *s) {
    if (s->hw) { SetWindowLongPtrW(s->hw, GWLP_USERDATA, 0); DestroyWindow(s->hw); }
    CanvasFree(&s->cv);
    ZeroMemory(s, sizeof *s);
}
static int DcNewSlot(void) { for (int i = 0; i < DC_SLOTS; i++) if (!g_dcs[i].used) return i; return -1; }
static int DcMask(const DcSlot *s) { int m = (1 << DS_N) - 1; for (int i = 0; i < s->n; i++) m &= g_dcKSz[s->kind[i]]; return m; }
static int DcPickSize(int mask, int want) {
    if (mask & DSB(want)) return want;
    for (int d = 1; d < DS_N; d++) { if (want - d >= 0 && (mask & DSB(want - d))) return want - d; if (want + d < DS_N && (mask & DSB(want + d))) return want + d; }
    return DS_S;
}
static int DcAddCard(int kind) {
    if (kind == DK_CUST && !DcAnyCw()) { MessageBoxW(NULL, L"还没有自定义小组件。请先到“小组件 → 自定义小组件”里创建，然后再回来添加自定义桌面卡片。", L"MiniDock", MB_OK | MB_ICONINFORMATION); return -1; }
    int i = DcNewSlot();
    if (i < 0) return -1;
    DcSlot *s = &g_dcs[i]; ZeroMemory(s, sizeof *s);
    s->used = 1; s->n = 1; s->kind[0] = (BYTE)kind; s->cid[0] = (kind == DK_PHOTO || kind == DK_CUST || kind == DK_BOX || kind == DK_WEATHER) ? DcNewCid() : 0; s->csz[0] = (BYTE)(g_bxAddSize >= 0 ? g_bxAddSize : g_dcKDef[kind]); s->size = g_bxAddSize >= 0 ? g_bxAddSize : g_dcKDef[kind]; s->mat = s->op = s->blur = -1;
    if (g_dcShown) {
        if (!g_dcGOk) { DcGeoGet(&g_dcG); g_dcGOk = TRUE; }
        int cw, ch, c = 0, r = 0; DcSpan(s, &cw, &ch);
        DcPlaceDefault(&g_dcG, s, cw, ch, &c, &r);
        s->col = c; s->row = r;   /* a full desktop no longer refuses the card (DcPlaceDefault stacks it) */
        DcSlotLayout(s, TRUE); DcZFix(TRUE);
    } else { s->col = DC_UNPLACED; s->row = DC_UNPLACED; }
    return i;
}
static void DcRemoveCard(DcSlot *s, int ci) {
    for (int i = ci; i + 1 < s->n; i++) { s->kind[i] = s->kind[i + 1]; s->csz[i] = s->csz[i + 1]; s->st[i] = s->st[i + 1]; s->var[i] = s->var[i + 1]; s->cid[i] = s->cid[i + 1]; }
    s->n--;
    if (s->n <= 0) { DcSlotKill(s); return; }
    if (s->n < 2) s->mode = 0;
    if (s->top >= s->n) s->top = s->n - 1;
    s->prevTop = s->top; s->slideT = 0;
    if (s->mode == 0) s->size = DcPickSize(DcMask(s), s->size);
    DcSlotLayout(s, TRUE);
}
/* v2.9.8: switching a box / photo wall / custom card off and on again keeps what was in it. Switching off "parks" the card: its settings stay in the ini under its id
   (a box's files are shown on the desktop again meanwhile); switching on puts the parked cards back with the same ids. */
static void DcParkAdd(int kind, DWORD cid, int size) {
    WCHAR v[1400], e[40]; GetPrivateProfileStringW(L"DcPark", L"List", L"", v, 1400, g_ini);
    wsprintfW(e, L"%s%d:%X:%d", v[0] ? L"," : L"", kind, cid, size);
    if (lstrlenW(v) + lstrlenW(e) < 1390) { lstrcatW(v, e); WritePrivateProfileStringW(L"DcPark", L"List", v, g_ini); }
}
static void DcParkCard(DcSlot *s, int c) {
    int kind = s->kind[c]; DWORD cid = s->cid[c]; if (!cid || (kind != DK_BOX && kind != DK_PHOTO && kind != DK_CUST && kind != DK_WEATHER)) return;
    if (kind == DK_BOX) {
        BoxSt *b = BxGet(cid);
        if (b) { for (int t = 0; t < BX_TABS; t++) { for (int k = 0; k < b->n[t]; k++) BxHide(b->it[t][k], FALSE); BxFreeTab(b, t); } BxSave(b); ZeroMemory(b, sizeof *b); }
    } else if (kind == DK_PHOTO) { for (int i = 0; i < PW_MAX; i++) if (g_pw[i].cid == cid) { PwFree(&g_pw[i]); ZeroMemory(&g_pw[i], sizeof g_pw[i]); } }
    DcParkAdd(kind, cid, s->csz[c]);
}
static BOOL DcUnpark(int kind) {
    WCHAR v[1400], keep[1400] = L""; GetPrivateProfileStringW(L"DcPark", L"List", L"", v, 1400, g_ini); BOOL any = FALSE;
    for (WCHAR *q = v; q && *q; ) {
        WCHAR *e = StrChrW(q, L','); if (e) *e++ = 0;
        int k = 0, sz = 0; unsigned cid = 0;
        if (swscanf(q, L"%d:%x:%d", &k, &cid, &sz) == 3 && k == kind) {
            g_bxAddSize = (sz >= 0 && sz < DS_N && (g_dcKSz[kind] & DSB(sz))) ? sz : -1;
            int si = DcAddCard(kind); g_bxAddSize = -1;
            if (si >= 0) { g_dcs[si].cid[0] = cid; any = TRUE; if (kind == DK_BOX) { BoxSt *b = BxGet(cid); if (b) for (int t = 0; t < b->ntab; t++) for (int i = 0; i < b->n[t]; i++) BxHide(b->it[t][i], TRUE); } }
            else { if (keep[0]) lstrcatW(keep, L","); lstrcatW(keep, q); }
        } else { if (keep[0]) lstrcatW(keep, L","); lstrcatW(keep, q); }
        q = e;
    }
    WritePrivateProfileStringW(L"DcPark", L"List", keep[0] ? keep : NULL, g_ini);
    return any;
}
static void DcRemoveKind(int kind) {
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *s = &g_dcs[i];
        if (!s->used) continue;
        for (int c = s->n - 1; c >= 0; c--) if (s->kind[c] == kind) { DcParkCard(s, c); if (s->n <= 1) { DcSlotKill(s); break; } DcRemoveCard(s, c); }
    }
}
static BOOL DcToggleKind(int kind) {   /* returns TRUE when the card now exists */
    BOOL had = DcHas(kind);
    if (had) DcRemoveKind(kind);
    else {
        g_dcOn = 1; DcLoad();
        if (!g_dcShown) { DcSaveCfg(); }
        if (!((kind == DK_BOX || kind == DK_PHOTO || kind == DK_CUST || kind == DK_WEATHER) && DcUnpark(kind)) && DcAddCard(kind) < 0 && g_dcShown) MessageBoxW(NULL, L"桌面上没有足够的空位了，请先移除或叠放一些卡片。", L"MiniDock", MB_OK | MB_ICONINFORMATION);
    }
    DcSaveSlots();
    return DcHas(kind);
}
static BOOL DcMerge(DcSlot *src, DcSlot *dst, int mode) {
    if (src == dst || !src->used || !dst->used || src->n + dst->n > DC_PER) return FALSE;
    int first = dst->n;
    if (mode == 0) {
        if (dst->mode == 1) return FALSE;
        int mask = DcMask(src) & DcMask(dst);
        if (!mask) return FALSE;
        dst->size = DcPickSize(mask, dst->size);
        for (int i = 0; i < dst->n; i++) dst->csz[i] = (BYTE)dst->size;
        for (int i = 0; i < src->n; i++) { dst->kind[dst->n] = src->kind[i]; dst->csz[dst->n] = (BYTE)dst->size; dst->st[dst->n] = src->st[i]; dst->var[dst->n] = src->var[i]; dst->cid[dst->n] = src->cid[i]; dst->n++; }
    } else {
        if (dst->mode == 0) for (int i = 0; i < dst->n; i++) dst->csz[i] = (BYTE)DcPickSize(g_dcKSz[dst->kind[i]], dst->size);
        for (int i = 0; i < src->n; i++) { dst->kind[dst->n] = src->kind[i]; dst->csz[dst->n] = src->mode == 0 ? (BYTE)DcPickSize(g_dcKSz[src->kind[i]], src->size) : src->csz[i]; dst->st[dst->n] = src->st[i]; dst->var[dst->n] = src->var[i]; dst->cid[dst->n] = src->cid[i]; dst->n++; }
        dst->mode = 1;
    }
    dst->top = first; dst->prevTop = first; dst->slideT = 0;
    DcSlotKill(src);
    int cw, ch; DcSpan(dst, &cw, &ch);
    if (!DcFree(&g_dcG, dst, dst->col, dst->row, cw, ch)) { int c, r; DcClampCell(&g_dcG, dst, &dst->col, &dst->row); if (DcFindFree(&g_dcG, dst, dst->col, dst->row, cw, ch, &c, &r)) { dst->col = c; dst->row = r; } }
    DcSlotLayout(dst, TRUE);
    return TRUE;
}

/* ---------- v4.0.0: 拖拽卡片到另一张卡片上——叠放 / 组合 ---------- */
static int g_dcDropTgt = -1, g_dcDropSide = 0;
static int DcDropSlot(void) {   /* 光标下那张卡片的下标，-1 表示没有 */
    POINT c; GetCursorPos(&c);
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *s = &g_dcs[i];
        if (!s->used || !s->hw || s->drag) continue;
        if (c.x >= s->px && c.x < s->px + s->cw && c.y >= s->py && c.y < s->py + s->ch) return i;
    }
    return -1;
}
static int DcDropSideOf(DcSlot *src, DcSlot *t) {   /* 0 叠放 1 左 2 右 3 上 4 下 */
    POINT c; GetCursorPos(&c);
    if (t->cw <= 0 || t->ch <= 0) return 0;
    float bx = (float)(c.x - t->px) / (float)t->cw, by = (float)(c.y - t->py) / (float)t->ch;
    if (bx < 0) bx = 0; if (bx > 1) bx = 1; if (by < 0) by = 0; if (by > 1) by = 1;
    int same = (src->mode == 0 && t->mode == 0 && src->cw == t->cw && src->ch == t->ch);
    if (same && bx > 0.22f && bx < 0.78f && by > 0.22f && by < 0.78f) return 0;   /* 同尺寸卡片正中：叠放 */
    float dl = bx, dr = 1.f - bx, dt = by, db = 1.f - by, m = dl; int sd = 1;
    if (dr < m) { m = dr; sd = 2; }
    if (dt < m) { m = dt; sd = 3; }
    if (db < m) { sd = 4; }
    return sd;
}
static void DcDropHintOff(DcSlot *s) {
    if (!s || !s->dvOn) return;
    s->dvOn = 0; s->dvSide = 0;
    if (s->used) DcRender(s, TRUE);
}
static void DcDropClearAll(void) {
    for (int i = 0; i < DC_SLOTS; i++) DcDropHintOff(&g_dcs[i]);
    g_dcDropTgt = -1; g_dcDropSide = 0;
}
static void DcDropTrack(DcSlot *src) {   /* 拖拽中：光标下的卡片显示叠放 / 组合示意 */
    if (!src || !src->used) { DcDropClearAll(); return; }
    int ti = DcDropSlot();
    if (ti < 0 || &g_dcs[ti] == src || g_dcs[ti].n + src->n > DC_PER) { DcDropClearAll(); return; }
    DcSlot *t = &g_dcs[ti];
    int sd = DcDropSideOf(src, t);
    if (g_dcDropTgt != ti) { if (g_dcDropTgt >= 0 && g_dcDropTgt < DC_SLOTS) DcDropHintOff(&g_dcs[g_dcDropTgt]); g_dcDropTgt = ti; }
    g_dcDropSide = sd;
    if (!t->dvOn || t->dvSide != sd) { t->dvOn = 1; t->dvSide = sd; DcRender(t, TRUE); }
}
static void DcRotFront(DcSlot *s, int first) {   /* 从左边 / 上边放下时，把新并入的卡片挪到最前面 */
    if (first <= 0 || first >= s->n || s->n > DC_PER) return;
    int n = s->n;
    BYTE k[DC_PER], z[DC_PER], v[DC_PER]; int t[DC_PER]; DWORD d[DC_PER];
    for (int i = 0; i < n; i++) { int j = (i - first + n) % n; k[j] = s->kind[i]; z[j] = s->csz[i]; v[j] = s->var[i]; t[j] = s->st[i]; d[j] = s->cid[i]; }
    for (int i = 0; i < n; i++) { s->kind[i] = k[i]; s->csz[i] = z[i]; s->var[i] = v[i]; s->st[i] = t[i]; s->cid[i] = d[i]; }
    s->top = 0; s->prevTop = 0; s->slideT = 0;
}
static BOOL DcDropCommit(DcSlot *src) {   /* 松手：完成叠放 / 组合，返回 TRUE 表示卡片已被并走 */
    int ti = g_dcDropTgt, sd = g_dcDropSide;
    DcDropClearAll();
    if (ti < 0 || ti >= DC_SLOTS || !g_dcs[ti].used || !src->used) return FALSE;
    DcSlot *t = &g_dcs[ti];
    int first = t->n;
    BOOL ok = (sd == 0) ? DcMerge(src, t, 0) : DcMerge(src, t, 1);
    if (!ok) return FALSE;
    if (sd == 1 || sd == 3) DcRotFront(t, first);
    DcSaveSlots();
    return TRUE;
}
static void DcPopCard(DcSlot *s, int ci) {   /* take one card out of a stack / board into a slot of its own */
    if (s->n < 2 || ci < 0 || ci >= s->n) return;
    int k = DcNewSlot(); if (k < 0) return;
    DcSlot *d = &g_dcs[k]; ZeroMemory(d, sizeof *d);
    d->used = 1; d->n = 1; d->kind[0] = s->kind[ci]; d->csz[0] = (BYTE)DcPickSize(g_dcKSz[s->kind[ci]], s->mode == 1 ? s->csz[ci] : s->size);
    d->size = d->csz[0]; d->mat = s->mat; d->op = s->op; d->blur = s->blur; d->st[0] = s->st[ci]; d->var[0] = s->var[ci]; d->cid[0] = s->cid[ci];
    DcRemoveCard(s, ci);
    int cw, ch, c = 0, r = 0; DcSpan(d, &cw, &ch);
    DcPlaceDefault(&g_dcG, d, cw, ch, &c, &r);
    if (!DcFree(&g_dcG, d, c, r, cw, ch)) { d->col = 0; d->row = 0; DcFindFree(&g_dcG, d, 0, 0, cw, ch, &d->col, &d->row); } else { d->col = c; d->row = r; }
    DcSlotLayout(d, TRUE);
}
static void DcSplit(DcSlot *s) { while (s->used && s->n > 1) DcPopCard(s, s->n - 1); DcZFix(TRUE); }
static void DcSlotName(const DcSlot *s, WCHAR *o) {
    if (s->n > 1) wsprintfW(o, L"%s 等 %d 张（%d,%d）", g_dcKName[s->kind[0]], s->n, s->col + 1, s->row + 1);
    else wsprintfW(o, L"%s（%d,%d）", g_dcKName[s->kind[0]], s->col + 1, s->row + 1);
}

/* ---------- actions ---------- */
static void DcToolSave(void) {
    WCHAR k[16], v[160];
    wsprintfW(v, L"%d", g_dcTool.nT); WritePrivateProfileStringW(L"Tool", L"N", v, g_ini);
    for (int i = 0; i < g_dcTool.nT; i++) { wsprintfW(k, L"T%d", i); wsprintfW(v, L"%d|%s", g_dcTool.done[i] ? 1 : 0, g_dcTool.todo[i]); WritePrivateProfileStringW(L"Tool", k, v, g_ini); }
    g_dcToolT = GetTickCount();
}
static void DcOpenKind(DcSlot *s, int kind, int ci) {
    RECT rc = { s->px, s->py, s->px + s->cw, s->py + s->ch };
    switch (kind) {
    case DK_CLOCK: case DK_CAL: g_wScr[W_CLOCK] = rc; ShowCalendar(); break;
    case DK_RES: g_wScr[W_RES] = rc; ShowResMon(); break;
    case DK_NET: g_wScr[W_NET] = rc; NetMenu(); break;
    case DK_BATT: g_wScr[W_BATT] = rc; ShowBattPopup(); break;
    case DK_POWER: g_wScr[W_POWER] = rc; ShowPowerMenu(); break;
    case DK_DESK: ToggleDesktop(); Kick(); break;
    case DK_HIC: ToggleDesktopIcons(); Kick(); break;
    case DK_TT: g_wScr[W_TT] = rc; ShowTimetable(); break;
    case DK_NOTE: ShowNote(); break;
    case DK_MEDIA: g_wScr[W_MEDIA] = rc; ShowMediaPopup(); break;
    case DK_WEATHER: g_wScr[W_WEATHER] = rc; ShowWxPopup(); break;
    case DK_PHOTO: if (ci >= 0 && ci < DC_PER) DcPhotoNext(s, ci); break;
    case DK_DEV: ShellExecuteW(NULL, L"open", L"ms-settings:bluetooth", NULL, NULL, SW_SHOWNORMAL); break;
    case DK_TODO: g_wScr[W_TOOL] = rc; ShowTool(); g_dcToolOk = FALSE; break;
    }
}
static void DcDoHit(DcSlot *s, const DcHit *ht) {
    HWND me = s->hw; int act = ht->act, arg = ht->arg, ci = ht->ci;
    g_dcBusy++;
    if (act == DA_OPEN) DcOpenKind(s, arg, ci);
    else if (act == DA_POWER) {
        static const int code[4] = { 0, 1, 3, 2 };
        if ((arg == 0 || arg == 1) && !(s->armAct == arg + 1 && GetTickCount() - s->armT < 3000)) { s->armAct = arg + 1; s->armT = GetTickCount(); }
        else { s->armAct = 0; DoPowerAction(code[arg]); }
    } else if (act == DA_TODO) {
        DcToolEnsure();
        if (arg >= 0 && arg < g_dcTool.nT) { g_dcTool.done[arg] = !g_dcTool.done[arg]; DcToolSave(); }
    } else if (act == DA_TODOADD) {
        WCHAR b[96] = L"";
        DcToolEnsure();
        if (g_dcTool.nT < 16 && InputBox(g_hwnd, L"添加待办", L"内容：", b, 96, NULL, NULL, 0)) {
            StrTrimW(b, L" \t");
            if (b[0]) { lstrcpynW(g_dcTool.todo[g_dcTool.nT], b, 96); g_dcTool.done[g_dcTool.nT] = 0; g_dcTool.nT++; DcToolSave(); }
        }
    } else if (act == DA_MD) {
        MdCmd(arg == 0 ? MDC_TOGGLE : arg == 1 ? MDC_NEXT : MDC_PREV, 0);
    } else if (act >= DA_BI && act <= DA_BP) { BxAction(s, act, arg, ci); DcSaveSlots();
    } else if (act == DA_CW) { if (arg >= 0 && arg < CW_N) CwRun(arg);
    } else if (act == DA_VAR) {
        if (ci >= 0 && ci < DC_PER && arg >= 0 && arg < 8) { s->var[ci] = (BYTE)arg; DcSaveSlots(); }
    } else if (act == DA_CALNAV) {
        if (ci >= 0 && ci < DC_PER) { if (arg == 0) s->st[ci] = 0; else s->st[ci] += arg; if (s->st[ci] > 600) s->st[ci] = 600; if (s->st[ci] < -600) s->st[ci] = -600; }
    }
    g_dcBusy--;
    if (g_dcPend && !g_dcBusy) { g_dcPend = 0; DcApplyHook(); }
    if (s->used && s->hw == me) { DcRender(s, TRUE); SetTimer(me, DC_TMR_ANIM, 400, NULL); }
}
static void DcAppearance(DcSlot *s) {
    FormFld f[3]; ZeroMemory(f, sizeof f);
    f[0].label = L"材质"; f[0].kind = 3; f[0].items = L"跟随全局设置|磨砂玻璃|纯色"; f[0].val = s->mat + 1;
    f[1].label = L"不透明度（10–100，留空 = 全局）"; f[1].kind = 0; if (s->op >= 10) wsprintfW(f[1].text, L"%d", s->op);
    f[2].label = L"模糊度（0–200，留空 = 全局）"; f[2].kind = 0; if (s->blur >= 0) wsprintfW(f[2].text, L"%d", s->blur);
    if (FormRun(L"卡片外观", f, 3, FALSE) != 1) return;
    s->mat = f[0].val - 1;
    s->op = f[1].text[0] ? _wtoi(f[1].text) : -1; if (s->op >= 0 && s->op < 10) s->op = 10; if (s->op > 100) s->op = 100;
    s->blur = f[2].text[0] ? _wtoi(f[2].text) : -1; if (s->blur > 200) s->blur = 200;
}
/* iOS-style size picker: one small icon per size, drawn in the proportions of that size, the current one highlighted */
typedef struct { int cur, sel, hover, n, z[DS_N]; RECT r[DS_N]; } DcSzPick;
static void DcSzDraw(PopCtx *c, GpGraphics *g) {
    DcSzPick *u = (DcSzPick *)c->u;
    ARGB ink = AppearanceDark(cfg.deskAppearance) ? ARGBC(255, 245, 245, 248) : ARGBC(255, 30, 30, 34);
    float cw = (float)Sc(60), ch = (float)Sc(56);
    for (int i = 0; i < u->n; i++) {
        float x = PM + Sc(6) + i * cw, y = (float)(PM + Sc(4));
        SetRect(&u->r[i], (int)x, (int)y, (int)(x + cw), (int)(y + ch));
        if (u->z[i] == u->cur) FillRR(g, AppearanceDark(cfg.deskAppearance) ? ARGBC(60, 255, 255, 255) : ARGBC(40, 0, 0, 0), x + 3, y, cw - 6, ch, (float)Sc(14));
        else if (u->hover == i) FillRR(g, AppearanceDark(cfg.deskAppearance) ? ARGBC(30, 255, 255, 255) : ARGBC(18, 0, 0, 0), x + 3, y, cw - 6, ch, (float)Sc(14));
        float iw = (float)Sc(8) * g_dcSw[u->z[i]], ih = (float)Sc(8) * g_dcSh[u->z[i]];
        float ix = x + (cw - iw) / 2, iy = y + (ch - ih) / 2;
        StrokeRR(g, ink, (float)Sc(2), ix, iy, iw, ih, (float)Sc(4));
        FillRR(g, ink, ix + Sc(3), iy + Sc(3), (float)Sc(5), (float)Sc(5), (float)Sc(2));   /* the little app square in the corner */
    }
}
static void DcSzMove(PopCtx *c, int x, int y) { DcSzPick *u = (DcSzPick *)c->u; POINT p = { x, y }; u->hover = -1; for (int i = 0; i < u->n; i++) if (PtInRect(&u->r[i], p)) u->hover = i; }
static void DcSzUp(PopCtx *c, int x, int y) { DcSzPick *u = (DcSzPick *)c->u; DcSzMove(c, x, y); if (u->hover >= 0) { u->sel = u->z[u->hover]; c->done = 1; } }
static int DcSizePick(int mask, int cur, POINT at) {
    DcSzPick u; ZeroMemory(&u, sizeof u); u.cur = cur; u.sel = -1; u.hover = -1;
    for (int z = 0; z < DS_N; z++) if (mask & DSB(z)) u.z[u.n++] = z;
    PopCtx *c = (PopCtx *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(PopCtx));
    if (!c) return -1;
    c->u = &u; c->draw = DcSzDraw; c->mv = DcSzMove; c->up = DcSzUp;
    RECT a = { at.x, at.y, at.x + 1, at.y + 1 };
    PopRun(&a, u.n * Sc(60) + Sc(12) + 2 * PM, Sc(64) + 2 * PM, c);
    HeapFree(GetProcessHeap(), 0, c);
    return u.sel;
}
static void DcContextMenu(DcSlot *s, int ci) {
    CmItem m[32], szs[DS_N], stk[DC_SLOTS], brd[DC_SLOTS], vrs[8], pwi[8], pwf[3], cus[8]; int n = 0, ns = 0, nk = 0, nb = 0, nvr = 0;
    BOOL board = s->mode == 1 && s->n > 1;
    if (ci < 0 || ci >= s->n) ci = s->top;
    if (s->kind[ci] == DK_BOX && BxItemMenu(s, ci)) return;
    int mask = board ? g_dcKSz[s->kind[ci]] : DcMask(s), cur = board ? s->csz[ci] : s->size;
    WCHAR title[64];
    wsprintfW(title, L"大小（%s）", g_dcKName[s->kind[ci]]);
    for (int z = 0; z < DS_N; z++) if (mask & DSB(z)) ns = CmAdd(szs, ns, 1000 + z, g_dcSzName[z], cur == z ? CM_CHECK : 0);
    if (ns > 1) n = CmAddSub(m, n, title, szs, ns);   /* the original two-level size menu, text labels */    {   int vn = DcVarN(s->kind[ci], cur), vc = s->var[ci] < vn ? s->var[ci] : 0;   /* v2.9.4: styles of this card at this size */
        if (vn > 1) { for (int q = 0; q < vn && q < 8; q++) nvr = CmAdd(vrs, nvr, 7000 + q, DcVarName(s->kind[ci], cur, q), vc == q ? CM_CHECK : 0); n = CmAddSub(m, n, L"样式", vrs, nvr); }
    }
    if (s->kind[ci] == DK_PHOTO) DcPhotoMenuAdd(m, &n, pwi, pwf, s, ci);
    if (s->kind[ci] == DK_CUST) DcCustMenuAdd(m, &n, cus, s, ci);
    if (s->kind[ci] == DK_BOX) BxMenuAdd(m, &n, s, ci);
    if (s->kind[ci] == DK_WEATHER) { n = CmAdd(m, n, 9000, L"选择城市…", 0); n = CmAdd(m, n, 9001, L"刷新天气", 0); n = CmAdd(m, n, 9002, L"再添加一张天气卡（别的城市）", 0); n = CmAdd(m, n, 0, L"", CM_SEP); }
    n = CmAdd(m, n, 6200, s->lock ? L"解除位置锁定" : L"锁定位置（不可拖动 / 调整大小）", s->lock ? CM_CHECK : 0);   /* v3.3.1: 位置固定 */
    n = CmAdd(m, n, 2000, L"外观（材质 / 不透明度）…", 0);
    n = CmAdd(m, n, 0, L"", CM_SEP);
    int nSepAt = n;   /* v2.9.6: the next separator is only drawn when something stands between the two */
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *o = &g_dcs[i]; WCHAR nm[72];
        if (!o->used || o == s || o->n + s->n > DC_PER) continue;
        DcSlotName(o, nm);
        if (o->mode == 0 && (DcMask(o) & DcMask(s)) && !board && s->mode == 0) nk = CmAdd(stk, nk, 3000 + i, nm, 0);
        nb = CmAdd(brd, nb, 4000 + i, nm, 0);
    }
    if (nk) n = CmAddSub(m, n, L"叠放到其它卡片（滚轮切换）", stk, nk);
    if (nb) n = CmAddSub(m, n, L"组合到其它卡片（平铺成大卡片）", brd, nb);
    if (s->n > 1) { n = CmAdd(m, n, 5000, L"全部拆开", 0); n = CmAdd(m, n, 5100, board ? L"取出这张卡片" : L"取出当前这张卡片", 0); }
    if (n > nSepAt) n = CmAdd(m, n, 0, L"", CM_SEP);
    n = CmAdd(m, n, 6000, s->n > 1 ? L"移除这张卡片" : L"移除桌面卡片", CM_RED);
    int own = 0;   /* this card's own second-level settings page */
    switch (s->kind[ci]) { case DK_CLOCK: case DK_CAL: own = 24; break; case DK_NET: own = 44; break; case DK_TT: own = 45; break; case DK_MEDIA: own = 48; break; case DK_CUST: own = 42; break; }
    if (own) n = CmAdd(m, n, 6101, L"当前卡片设置…", 0);
    n = CmAdd(m, n, 6100, L"桌面卡片设置…", 0);
    POINT p; GetCursorPos(&p);
    HWND me = s->hw;
    gMenuOpen = TRUE; ClosePreview(); g_dcBusy++;
    int r = ShowMenu(m, n, p.x, p.y);
    g_dcBusy--; gMenuOpen = FALSE; gLastNear = GetTickCount();
    if (r == 1999) { int z = DcSizePick(mask, cur, p); r = (z >= 0 && z != cur) ? 1000 + z : 0; }
    if (!r || !s->used || s->hw != me) { if (g_dcPend && !g_dcBusy) { g_dcPend = 0; DcApplyHook(); } return; }
    g_dcBusy++;
    if (r >= 1000 && r < 1000 + DS_N) {
        int z = r - 1000;
        if (board) s->csz[ci] = (BYTE)z; else { s->size = z; s->fw = s->fh = 0; for (int i = 0; i < s->n; i++) s->csz[i] = (BYTE)z; }   /* v3.3.1: 选回预设档位就清掉任意尺寸 */
        int cw, ch; DcSpan(s, &cw, &ch);
        DcClampCell(&g_dcG, s, &s->col, &s->row);
        if (!DcFree(&g_dcG, s, s->col, s->row, cw, ch)) { int c, rr; if (DcFindFree(&g_dcG, s, s->col, s->row, cw, ch, &c, &rr)) { s->col = c; s->row = rr; } else { /* no room: undo */ if (board) s->csz[ci] = (BYTE)cur; else { s->size = cur; for (int i = 0; i < s->n; i++) s->csz[i] = (BYTE)cur; } } }
        DcSlotLayout(s, TRUE);
    } else if (r >= 8000 && r < 8200) { BxCmd(s, ci, r); if (s->used) DcSlotLayout(s, TRUE);   /* a dissolved box has killed the slot: laying it out again made a ghost clock card */
    } else if (r >= 7200 && r < 7240) { if (r == 7231) DcAddCard(DK_CUST); else if (r < 7208) CuSetMask(s->cid[ci], CuMask(s->cid[ci]) ^ (1 << (r - 7200))); DcSlotLayout(s, TRUE);
    } else if (r >= 7100 && r < 7200) { DcPhotoCmd(s, ci, r); DcSlotLayout(s, TRUE); }
    else if (r >= 7000 && r < 7008) { s->var[ci] = (BYTE)(r - 7000); DcSlotLayout(s, TRUE); }
    else if (r == 2000) DcAppearance(s), DcSlotLayout(s, TRUE);
    else if (r == 6200) { s->lock = !s->lock; DcRender(s, TRUE); }   /* v3.3.1: 切换位置锁定 */
    else if (r == 9000) { WCHAR b[40] = L""; if (s->cid[ci] && WxPickCity(b, 40, TRUE)) { WxCardSetCity(s->cid[ci], b); DcRender(s, TRUE); } }
    else if (r == 9001) { WxSlotPush(WxCardCity(s->cid[ci])); WxRefreshNow(); WxSlotPop(); }
    else if (r == 9002) DcAddCard(DK_WEATHER);
    else if (r >= 3000 && r < 3000 + DC_SLOTS) DcMerge(s, &g_dcs[r - 3000], 0);
    else if (r >= 4000 && r < 4000 + DC_SLOTS) DcMerge(s, &g_dcs[r - 4000], 1);
    else if (r == 5000) DcSplit(s);
    else if (r == 5100) DcPopCard(s, ci);
    else if (r == 6000) { DWORD pc = (s->kind[ci] == DK_PHOTO || s->kind[ci] == DK_CUST) ? s->cid[ci] : 0, bc = s->kind[ci] == DK_BOX ? s->cid[ci] : 0; if (s->n > 1) DcRemoveCard(s, ci); else DcSlotKill(s); if (pc) PwForget(pc); if (bc) BxForget(bc, TRUE); }
    else if (r == 6100) { ShowSettings(47); }
    else if (r == 6101) { ShowSettings(own); }
    DcSaveSlots();
    DcZFix(TRUE);
    g_dcBusy--;
    if (g_dcPend && !g_dcBusy) { g_dcPend = 0; DcApplyHook(); }
}
static int DcHitAt(DcSlot *s, int x, int y) {
    POINT p = { x, y };
    for (int i = s->nh - 1; i >= 0; i--) if (PtInRect(&s->h[i].r, p)) return i;
    return -1;
}
static void DcDrop(DcSlot *s) {
    int cw, ch, pad = DcPad(s); DcSpan(s, &cw, &ch);
    int col = (int)floorf((float)(s->px + pad - g_dcG.ox) / g_dcG.unit + 0.5f), row = (int)floorf((float)(s->py + pad - g_dcG.oy) / g_dcG.unit + 0.5f);
    if (col > g_dcG.cols - cw) col = g_dcG.cols - cw;
    if (row > g_dcG.rows - ch) row = g_dcG.rows - ch;
    if (col < g_dcG.cmin) col = g_dcG.cmin; if (row < g_dcG.rmin) row = g_dcG.rmin;
    if (!DcFree(&g_dcG, s, col, row, cw, ch)) { int c, r; if (DcFindFree(&g_dcG, s, col, row, cw, ch, &c, &r)) { col = c; row = r; } else { col = s->col; row = s->row; } }
    s->col = col; s->row = row;
    int x, y, w, h; DcOuterRect(&g_dcG, s, col, row, &x, &y, &w, &h);
    s->fx = s->px; s->fy = s->py; s->tx = x; s->ty = y; s->ta = GetTickCount() | 1;
    SetTimer(s->hw, DC_TMR_ANIM, 8, NULL);
    DcSaveSlots();
}
/* v3.3.1: 边缘拖拽调整大小 —— 返回 0 无边 / 1 右 / 2 下 / 3 右下 */
static int DcEdgeAt(DcSlot *s, int x, int y) {
    if (s->lock) return 0;                                  /* 位置锁定后不可调整大小 */
    if (s->mode == 1 && s->n > 1) return 0;                  /* 平铺大卡片的尺寸由排版决定 */
    int sh = Sc(DC_SH), g = Sc(6);
    if (x < sh || y < sh || x >= sh + s->cw || y >= sh + s->ch) return 0;
    int nr = x >= sh + s->cw - g, nb = y >= sh + s->ch - g;
    if (!nr && !nb) return 0;
    if (DcHitAt(s, x, y) >= 0) return 0;                     /* 不抢占卡片上的按钮 */
    return (nr && nb) ? 3 : (nr ? 1 : 2);
}
static LRESULT CALLBACK DcProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h == g_dcCtl) {
        if (m == WM_TIMER && w == DC_TMR_TICK) { DcTick(); return 0; }
        return DefWindowProcW(h, m, w, l);
    }
    DcSlot *s = (DcSlot *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!s || !s->used || s->hw != h) return DefWindowProcW(h, m, w, l);
    int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), sh = Sc(DC_SH);
    switch (m) {
    case WM_NCHITTEST: {
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ScreenToClient(h, &p);
        return (p.x >= sh && p.y >= sh && p.x < sh + s->cw && p.y < sh + s->ch) ? HTCLIENT : HTTRANSPARENT;
    }
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SETCURSOR: {
        LPCWSTR id = IDC_ARROW; int e = 0;
        if (s->rsz) e = s->redge;
        else if (!s->drag) { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); e = DcEdgeAt(s, p.x, p.y); }
        if (s->drag && s->moved) id = IDC_SIZEALL;
        else if (e == 1) id = IDC_SIZEWE;
        else if (e == 2) id = IDC_SIZENS;
        else if (e == 3) id = IDC_SIZENWSE;
        SetCursor(LoadCursor(NULL, id));
        return TRUE;
    }
    case WM_LBUTTONDOWN: {
        POINT c; GetCursorPos(&c);
        { int hi = DcHitAt(s, x, y); if (hi >= 0 && s->h[hi].act == DA_BI) { g_bxP.s = s; g_bxP.ci = s->h[hi].ci; g_bxP.idx = s->h[hi].arg; g_bxP.pt = c; g_bxP.on = 1; SetCapture(h); return 0; } }
        { int e = DcEdgeAt(s, x, y);   /* v3.3.1: 从边缘开始拖拽大小 */
          if (e) { s->rsz = 1; s->redge = e; s->rsx = c.x; s->rsy = c.y; s->rszW0 = s->cw > 0 ? s->cw : g_dcSw[s->size] * (g_dcG.unit > 0 ? g_dcG.unit : Sc(DC_UNIT)); s->rszH0 = s->ch > 0 ? s->ch : g_dcSh[s->size] * (g_dcG.unit > 0 ? g_dcG.unit : Sc(DC_UNIT)); s->rszApplied = s->size; s->ta = 0; SetCapture(h); return 0; } }
        SetCapture(h); s->drag = 1; s->moved = 0; s->sx = c.x; s->sy = c.y; s->ox = s->px; s->oy = s->py; s->ta = 0;
        g_dcDropTgt = -1; g_dcDropSide = 0;   /* v4.0.0: 新的一次拖拽，清掉上次的示意 */
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (g_bxP.on && g_bxP.s == s && GetCapture() == h) {   /* v2.9.6: a box icon is being pulled out */
            POINT c; GetCursorPos(&c);
            if (abs(c.x - g_bxP.pt.x) > Sc(6) || abs(c.y - g_bxP.pt.y) > Sc(6)) { g_bxP.on = 0; ReleaseCapture(); BxDragOut(s, g_bxP.ci, g_bxP.idx); }
            return 0;
        }
        if (!s->tracking) { TRACKMOUSEEVENT te = { sizeof te, TME_LEAVE, h, 0 }; TrackMouseEvent(&te); s->tracking = 1; DcRender(s, TRUE); }
        if (s->rsz && GetCapture() == h) {   /* v3.3.1: 任意尺寸——按像素连续调整，不再吸附到固定档位，也没有上限 */
            POINT c; GetCursorPos(&c);
            int dx = c.x - s->rsx, dy = c.y - s->rsy;
            int minW = Sc(140), minH = Sc(120);
            int nw = s->rszW0 + dx, nh = s->rszH0 + dy;
            if (s->redge & 1) { if (nw < minW) nw = minW; s->fw = nw; }
            if (s->redge & 2) { if (nh < minH) nh = minH; s->fh = nh; }
            DcSlotLayout(s, TRUE);
            return 0;
        }
        if (!s->lock && s->drag && GetCapture() == h) {
            POINT c; GetCursorPos(&c);
            int dx = c.x - s->sx, dy = c.y - s->sy;
            if (!s->moved && ((dx < 0 ? -dx : dx) > Sc(5) || (dy < 0 ? -dy : dy) > Sc(5))) { s->moved = 1; DcRender(s, FALSE); }
            if (s->moved) {
                int nx = s->ox + dx, ny = s->oy + dy;
                if (nx < g_dcG.mon.left) nx = g_dcG.mon.left; if (ny < g_dcG.mon.top) ny = g_dcG.mon.top;
                if (nx + s->cw > g_dcG.mon.right) nx = g_dcG.mon.right - s->cw; if (ny + s->ch > g_dcG.mon.bottom) ny = g_dcG.mon.bottom - s->ch;
                s->px = nx; s->py = ny;
                DcDropTrack(s);   /* v4.0.0: 叠放 / 组合示意 */
                if (GetTickCount() - s->lastDraw > 70) DcRender(s, TRUE); else CanvasPresentA(&s->cv, h, s->px - sh, s->py - sh, 236);
            }
            return 0;
        }
        int hi = DcHitAt(s, x, y), hv = (hi >= 0 && s->h[hi].act == DA_POWER) ? 100 + s->h[hi].arg : -1;
        if (hv != s->hover) { s->hover = hv; DcRender(s, TRUE); }
        return 0;
    }
    case WM_MOUSELEAVE: s->tracking = 0; s->hover = -1; DcRender(s, TRUE); return 0;
    case WM_LBUTTONUP: {
        if (g_bxP.on && g_bxP.s == s) { g_bxP.on = 0; if (GetCapture() == h) ReleaseCapture(); int hi = DcHitAt(s, x, y); if (hi >= 0 && s->h[hi].act == DA_BI) { DcHit ht = s->h[hi]; DcDoHit(s, &ht); } return 0; }
        if (s->rsz) { s->rsz = 0; s->moved = 0; if (GetCapture() == h) ReleaseCapture(); DcSaveSlots(); DcRender(s, TRUE); return 0; }   /* v3.3.1: 结束调整大小 */
        BOOL was = s->drag, mv = s->moved;
        if (GetCapture() == h) ReleaseCapture();
        s->drag = 0;
        if (!was) return 0;
        if (mv) { s->moved = 0; if (DcDropCommit(s)) return 0; DcDrop(s); return 0; }   /* v4.0.0: 落在别的卡片上就叠放 / 组合 */
        int hi = DcHitAt(s, x, y);
        if (hi >= 0) { DcHit ht = s->h[hi]; DcDoHit(s, &ht); }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (s->rsz) { s->rsz = 0; DcSaveSlots(); DcRender(s, TRUE); return 0; }   /* v3.3.1: 调整大小被打断也要落盘 */
        if (s->drag && s->moved) { s->drag = 0; s->moved = 0; if (DcDropCommit(s)) return 0; DcDrop(s); } else s->drag = 0; return 0;
    case WM_RBUTTONUP: { if (!cfg.cmDc) return 0;  /* v3.3.1: the card menu can be switched off */
        int hi = DcHitAt(s, x, y); DcContextMenu(s, hi >= 0 ? s->h[hi].ci : s->top); return 0; }
    case WM_MOUSEWHEEL: {
        { int bc = -1; for (int q = 0; q < s->n; q++) if (s->kind[q] == DK_BOX && (s->mode == 1 || q == s->top)) { bc = q; break; }
          if (bc >= 0) {   /* a box: Ctrl + wheel = icon size, wheel = scroll the rows */
              BoxSt *b = BxGet(s->cid[bc]);
              if (b && !(b->pw[0] && !b->unlocked)) { int up = (short)HIWORD(w) > 0; if (LOWORD(w) & MK_CONTROL) { b->isz += up ? 4 : -4; if (b->isz < 24) b->isz = 24; if (b->isz > 112) b->isz = 112; BxSave(b); } else b->scroll += up ? -1 : 1; DcRender(s, TRUE); return 0; }
          } }
        if (s->mode == 1 || s->n < 2) return 0;
        int dir = (short)HIWORD(w) > 0 ? -1 : 1;
        s->prevTop = s->top; s->top = (s->top + dir + s->n) % s->n; s->slideDir = dir; s->slideT = GetTickCount() | 1;
        SetTimer(h, DC_TMR_ANIM, 8, NULL);
        DcRender(s, TRUE); DcSaveSlots();
        return 0;
    }
    case WM_TIMER:
        if (w == DC_TMR_ANIM) {
            DWORD now = GetTickCount(); BOOL busy = FALSE;
            if (s->ta) {
                float t = (now - s->ta) / 170.f;
                if (t >= 1.f) { s->px = s->tx; s->py = s->ty; s->ta = 0; }
                else { float e = 1.f - (1.f - t) * (1.f - t) * (1.f - t); s->px = s->fx + (int)((s->tx - s->fx) * e); s->py = s->fy + (int)((s->ty - s->fy) * e); busy = TRUE; }
                DcRender(s, TRUE);
            }
            if (s->slideT) { if (now - s->slideT >= 230) { s->slideT = 0; DcRender(s, TRUE); } else { busy = TRUE; if (!s->ta) DcRender(s, TRUE); } }
            if (!busy) KillTimer(h, DC_TMR_ANIM);
            return 0;
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* ---------- life cycle ---------- */
static BOOL g_dcReg;
static void DcRedrawAll(void) {
    for (int i = 0; i < DC_SLOTS; i++) { DcSlot *s = &g_dcs[i]; if (s->used && s->hw && !s->drag && !s->ta) DcRender(s, TRUE); }
}
static void DcTick(void) {
    static int n;
    if (!g_dcShown) return;
    n++;
    BOOL all = FALSE;
    DcGeo G; DcGeoGet(&G);
    if (!EqualRect(&G.work, &g_dcWorkLast) || g_dpi != g_dcLastDpi) { DcLayoutAll(); DcZFix(TRUE); all = TRUE; }
    if (!all) for (int i = 0; i < DC_SLOTS; i++) {   /* v2.9.7+: after a reboot the cards were sometimes created before the desktop / GDI were ready and stayed invisible until switched off and on: retry here */
        DcSlot *s = &g_dcs[i]; if (s->used && (!s->hw || !s->cv.g || !IsWindowVisible(s->hw))) { DcLayoutAll(); DcZFix(TRUE); all = TRUE; break; }
    }
    if (AppearanceDark(cfg.deskAppearance) != g_dcLastDark) { g_dcLastDark = AppearanceDark(cfg.deskAppearance); DcTexFree(); all = TRUE; }
    if (n % 5 == 0) { DWORD sg = DcWallSig(); if (sg != g_dcWallStamp) { DcWallFree(); all = TRUE; } }
    DcSample(); BxTick();
    for (int i = 0; i < DC_SLOTS; i++) { DcSlot *s = &g_dcs[i]; if (s->used && s->hw && s->armAct && GetTickCount() - s->armT > 3000) s->armAct = 0; }
    if (!all) DcRedrawAll(); else { for (int i = 0; i < DC_SLOTS; i++) if (g_dcs[i].used && !g_dcs[i].drag) { g_dcs[i].ta = 0; DcRender(&g_dcs[i], TRUE); } }
    DcZFix(FALSE);
}
static void DcTimerSync(void) { if (g_dcCtl) SetTimer(g_dcCtl, DC_TMR_TICK, EcoActive() ? 3000 : 1000, NULL); }
static void DcShow(void) {
    if (g_dcShown) return;
    if (!g_dcReg) {
        WNDCLASSW wc; ZeroMemory(&wc, sizeof wc);
        wc.lpfnWndProc = DcProc; wc.hInstance = g_inst; wc.lpszClassName = DC_CLS; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClassW(&wc); g_dcReg = TRUE;
    }
    g_dcCtl = CreateWindowExW(0, DC_CLS, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, g_inst, NULL);
    g_dcShown = TRUE; g_dcLastDark = AppearanceDark(cfg.deskAppearance);
    DcLayoutAll(); DcZFix(TRUE);
    DcSample(); DcRedrawAll();
    DcTimerSync();
}
static void DcHide(void) {
    if (!g_dcShown) return;
    g_dcShown = FALSE;
    if (g_dcCtl) { KillTimer(g_dcCtl, DC_TMR_TICK); DestroyWindow(g_dcCtl); g_dcCtl = NULL; }
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *s = &g_dcs[i]; if (!s->used) continue;
        if (s->hw) { SetWindowLongPtrW(s->hw, GWLP_USERDATA, 0); DestroyWindow(s->hw); s->hw = NULL; }
        CanvasFree(&s->cv); s->ta = 0; s->drag = 0; s->slideT = 0;
    }
    DcWallFree(); DcFontsFree();
    if (g_dcBt.u && g_dcBt.u->done) DcBattPoll();
    g_dcToolOk = FALSE; g_dcGOk = FALSE;
    TrimMemSoon();
}
static void DcApply(void) {   /* called by ApplySettings after every change */
    if (!g_dcLoaded) DcLoad();
    if (g_dcBusy) { g_dcPend = 1; return; }
    if (g_dcBlur < 0) g_dcBlur = 0; if (g_dcBlur > 200) g_dcBlur = 200;
    if (g_dcOp < 10) g_dcOp = 10; if (g_dcOp > 100) g_dcOp = 100;
    if (g_dcRad < 6) g_dcRad = 6; if (g_dcRad > 40) g_dcRad = 40;
    static int last[11] = { -9, -9, -9, -9, -9, -9, -9, -9, -9, -9, -9 };
    int cur[11] = { g_dcOn, g_dcMat, g_dcBlur, g_dcOp, g_dcColD, g_dcColL, g_dcRad, g_dcFollow, g_dcFollow && cfg.wColorOn ? cfg.wTheme : -2, LgStamp(), g_dcGapPx };
    BOOL changed = memcmp(last, cur, sizeof cur) != 0;
    if (changed) { memcpy(last, cur, sizeof cur); DcSaveCfg(); }
    if (g_dcOn && !g_dcShown) DcShow();
    else if (!g_dcOn && g_dcShown) DcHide();
    else if (g_dcOn && changed) {
        DcTexFree();
        if (cur[6] != 0) { for (int i = 0; i < DC_SLOTS; i++) g_dcs[i].ta = 0; }
        DcRedrawAll();
    }
    if (g_dcOn) DcTimerSync();
}
static void DcApplyHook(void) { DcApply(); }
static void DcDisplayChange(void) { if (g_dcShown) { SetRectEmpty(&g_dcWorkLast); DcTick(); } }
static void DcShutdown(void) { if (g_dcShown) DcHide(); }
static void DcClearAll(void) {
    for (int i = 0; i < DC_SLOTS; i++) if (g_dcs[i].used) DcSlotKill(&g_dcs[i]);
    DcSaveSlots();
}
static void DcArrange(void) {   /* put every card back on the grid, top-right first */
    if (!g_dcShown) return;
    for (int i = 0; i < DC_SLOTS; i++) if (g_dcs[i].used) { g_dcs[i].col = 9999; g_dcs[i].row = 9999; }
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *s = &g_dcs[i]; if (!s->used) continue;
        int cw, ch, c = 0, r = 0; DcSpan(s, &cw, &ch);
        DcPlaceDefault(&g_dcG, s, cw, ch, &c, &r); s->col = c; s->row = r;
    }
    DcLayoutAll(); DcSaveSlots();
}
