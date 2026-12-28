/* ======================= v2.9.3: media control widget =======================
   Reads the system media session (the one Windows shows on the lock screen / volume flyout) through the WinRT class
   Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager, which is called through raw COM vtables because the toolchain has no header for it.
   The worker thread only exists while the widget is switched on.  Everything that touches the session is read-only except the transport commands.
   Slot numbers below = 6 (IUnknown + IInspectable) + the method's position in its interface. */
typedef struct {
    WCHAR title[160], artist[120], app[160];
    int status;               /* 0 no session, 4 playing, 5 paused (the PlaybackStatus enum) */
    LONGLONG pos, dur;        /* 100 ns units, position as of "stamp" */
    DWORD stamp;
    int shuffle, repeat;      /* repeat: 0 off, 1 track, 2 list */
    BOOL canNext, canPrev;
    GpBitmap *cover;
    DWORD coverVer;
} MdInfo;
static MdInfo g_md;
static CRITICAL_SECTION g_mdCs;
static BOOL g_mdCsInit;
static volatile DWORD g_mdCardTick;   /* a desktop card asked for data a moment ago */
#define MD_WANT() (cfg.mediaW || g_mdFast || (g_mdCardTick && GetTickCount() - g_mdCardTick < 4000))
static volatile LONG g_mdRun, g_mdFast, g_mdCmd;
static LONGLONG g_mdArg;
enum { MDC_TOGGLE = 1, MDC_NEXT, MDC_PREV, MDC_SHUFFLE, MDC_REPEAT, MDC_SEEK };
#define MDV(o, i) (((void ***)(o))[0][i])
typedef HRESULT (WINAPI *MdFn1)(void *, void **);
static void MdRel(void *o) { if (o) ((ULONG (WINAPI *)(void *))MDV(o, 2))(o); }
static void *MdWait(void *op, DWORD ms) {   /* IAsyncOperation<object>: poll IAsyncInfo, then GetResults; the operation is released */
    if (!op) return NULL;
    static const GUID iidInfo = { 0x00000036, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    void *info = NULL, *res = NULL; int st = 0;
    ((HRESULT (WINAPI *)(void *, const GUID *, void **))MDV(op, 0))(op, &iidInfo, &info);
    if (info) {
        DWORD t0 = GetTickCount();
        for (;;) { int s = 0; if (FAILED(((HRESULT (WINAPI *)(void *, int *))MDV(info, 7))(info, &s))) break; st = s; if (s != 0 || GetTickCount() - t0 > ms) break; Sleep(6); }
        MdRel(info);
    }
    if (st == 1) ((MdFn1)MDV(op, 8))(op, &res);
    MdRel(op);
    return res;
}
static LONGLONG MdI64(void *o, int slot) { LONGLONG v = 0; if (o) ((HRESULT (WINAPI *)(void *, LONGLONG *))MDV(o, slot))(o, &v); return v; }

typedef HRESULT (WINAPI *PFN_RoInit)(int);
typedef HRESULT (WINAPI *PFN_RoGAF)(void *, const GUID *, void **);
typedef HRESULT (WINAPI *PFN_WCStr)(const WCHAR *, UINT, void **);
typedef HRESULT (WINAPI *PFN_WDStr)(void *);
typedef const WCHAR *(WINAPI *PFN_WGRaw)(void *, UINT *);
typedef HRESULT (WINAPI *PFN_CSOR)(IUnknown *, const GUID *, void **);
static PFN_WDStr g_mdWDS; static PFN_WGRaw g_mdWGR;
static void MdHs(void *hs, WCHAR *out, int cch) { out[0] = 0; if (!hs || !g_mdWGR) return; UINT n = 0; const WCHAR *r = g_mdWGR(hs, &n); if (r) lstrcpynW(out, r, (int)(n < (UINT)cch - 1 ? n + 1 : (UINT)cch)); if (g_mdWDS) g_mdWDS(hs); }

static GpBitmap *MdLoadCover(void *props, PFN_CSOR csor) {
    if (!props || !csor) return NULL;
    static const GUID iidRef = { 0x33EE3134, 0x1DD6, 0x4E3A, { 0x80, 0x67, 0xD1, 0xC1, 0x62, 0xE8, 0x64, 0x2B } };   /* IRandomAccessStreamReference */
    static const GUID iidStream = { 0x0000000C, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    void *th = NULL, *ref = NULL;
    for (int slot = 15; slot >= 14 && !ref; slot--) {   /* Thumbnail; the object is checked, so a neighbouring slot can never be mistaken for it */
        th = NULL;
        ((MdFn1)MDV(props, slot))(props, &th);
        if (th) { ((HRESULT (WINAPI *)(void *, const GUID *, void **))MDV(th, 0))(th, &iidRef, &ref); MdRel(th); }
    }
    if (!ref) return NULL;
    GpBitmap *out = NULL;
    void *op = NULL, *rs = NULL;
    ((MdFn1)MDV(ref, 6))(ref, &op);   /* OpenReadAsync */
    rs = MdWait(op, 1500);
    if (rs) {
        IStream *st = NULL;
        if (SUCCEEDED(csor((IUnknown *)rs, &iidStream, (void **)&st)) && st) {
            GpBitmap *b = NULL; UINT w = 0, h = 0;
            if (GdipCreateBitmapFromStream(st, &b) == 0 && b && GdipGetImageWidth(b, &w) == 0 && GdipGetImageHeight(b, &h) == 0 && w && h) {
                GpBitmap *dst = NULL;
                if (GdipCreateBitmapFromScan0(192, 192, 0, PXF_PARGB, NULL, &dst) == 0 && dst) {
                    GpGraphics *g = NULL;
                    if (GdipGetImageGraphicsContext(dst, &g) == 0 && g) {
                        UINT side = w < h ? w : h;
                        GdipSetInterpolationMode(g, 7);
                        GdipDrawImageRectRect(g, b, 0, 0, 192, 192, (REAL)((w - side) / 2), (REAL)((h - side) / 2), (REAL)side, (REAL)side, 2, NULL, NULL, NULL);
                        GdipDeleteGraphics(g);
                        out = dst;
                    } else GdipDisposeImage(dst);
                }
            }
            if (b) GdipDisposeImage(b);
            st->lpVtbl->Release(st);
        }
        MdRel(rs);
    }
    MdRel(ref);
    return out;
}
static void MdPressKey(WORD vk) { keybd_event((BYTE)vk, 0, KEYEVENTF_EXTENDEDKEY, 0); keybd_event((BYTE)vk, 0, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0); }

static DWORD WINAPI MdThread(LPVOID unused) {
    (void)unused;
    HMODULE cb = LoadLibraryW(L"combase.dll"), sh = LoadLibraryW(L"shcore.dll");
    PFN_RoInit roInit = cb ? (PFN_RoInit)GetProcAddress(cb, "RoInitialize") : NULL;
    PFN_RoGAF roGaf = cb ? (PFN_RoGAF)GetProcAddress(cb, "RoGetActivationFactory") : NULL;
    PFN_WCStr wcs = cb ? (PFN_WCStr)GetProcAddress(cb, "WindowsCreateString") : NULL;
    g_mdWDS = cb ? (PFN_WDStr)GetProcAddress(cb, "WindowsDeleteString") : NULL;
    g_mdWGR = cb ? (PFN_WGRaw)GetProcAddress(cb, "WindowsGetStringRawBuffer") : NULL;
    PFN_CSOR csor = sh ? (PFN_CSOR)GetProcAddress(sh, "CreateStreamOverRandomAccessStream") : NULL;
    void *mgr = NULL;
    if (roInit && roGaf && wcs && g_mdWDS && g_mdWGR) {
        roInit(1);
        static const WCHAR cls[] = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
        static const GUID iidStat = { 0x2050C4EE, 0x11A0, 0x57DE, { 0xAE, 0xD7, 0xC9, 0x7C, 0x70, 0x33, 0x82, 0x45 } };   /* ...ManagerStatics */
        void *hs = NULL, *fac = NULL;
        if (SUCCEEDED(wcs(cls, (UINT)lstrlenW(cls), &hs)) && hs) {
            roGaf(hs, &iidStat, &fac); g_mdWDS(hs);
            if (fac) { void *op = NULL; ((MdFn1)MDV(fac, 6))(fac, &op); mgr = MdWait(op, 4000); MdRel(fac); }
        }
    }
    if (!mgr) { LogEvent(L"media-session-manager-unavailable", 0); InterlockedExchange(&g_mdRun, 0); return 0; }
    WCHAR lastKey[300] = L"";
    while (MD_WANT()) {
        void *se = NULL;
        ((MdFn1)MDV(mgr, 6))(mgr, &se);   /* GetCurrentSession */
        /* a pending command goes to this very session */
        LONG cmd = InterlockedExchange(&g_mdCmd, 0); LONGLONG arg = g_mdArg;
        MdInfo n; ZeroMemory(&n, sizeof n);
        if (se) {
            void *hs = NULL; ((MdFn1)MDV(se, 6))(se, &hs); MdHs(hs, n.app, 160);
            if (cmd) {
                void *op = NULL; HRESULT hr = E_FAIL;
                if (cmd == MDC_TOGGLE) hr = ((MdFn1)MDV(se, 20))(se, &op);
                else if (cmd == MDC_NEXT) hr = ((MdFn1)MDV(se, 16))(se, &op);
                else if (cmd == MDC_PREV) hr = ((MdFn1)MDV(se, 17))(se, &op);
                else if (cmd == MDC_SHUFFLE) hr = ((HRESULT (WINAPI *)(void *, BYTE, void **))MDV(se, 23))(se, (BYTE)(g_md.shuffle ? 0 : 1), &op);
                else if (cmd == MDC_REPEAT) hr = ((HRESULT (WINAPI *)(void *, int, void **))MDV(se, 21))(se, (g_md.repeat + 1) % 3 == 0 ? 0 : (g_md.repeat + 1) % 3, &op);   /* none -> track -> list */
                else if (cmd == MDC_SEEK) hr = ((HRESULT (WINAPI *)(void *, LONGLONG, void **))MDV(se, 24))(se, arg, &op);
                if (op) MdRel(op);
                if (FAILED(hr) && cmd <= MDC_PREV) MdPressKey(cmd == MDC_TOGGLE ? VK_MEDIA_PLAY_PAUSE : cmd == MDC_NEXT ? VK_MEDIA_NEXT_TRACK : VK_MEDIA_PREV_TRACK);
                Sleep(120);
            }
            void *pi = NULL; ((MdFn1)MDV(se, 9))(se, &pi);   /* GetPlaybackInfo */
            if (pi) {
                int st = 0; ((HRESULT (WINAPI *)(void *, int *))MDV(pi, 7))(pi, &st); n.status = (st >= 0 && st <= 5) ? st : 0;
                void *r = NULL; ((MdFn1)MDV(pi, 11))(pi, &r);   /* IsShuffleActive: IReference<bool> */
                if (r) { BYTE b = 0; ((HRESULT (WINAPI *)(void *, BYTE *))MDV(r, 6))(r, &b); n.shuffle = b != 0; MdRel(r); }
                r = NULL; ((MdFn1)MDV(pi, 9))(pi, &r);          /* AutoRepeatMode: IReference<enum> (0 none, 1 track, 2 list) */
                if (r) { int v = 0; ((HRESULT (WINAPI *)(void *, int *))MDV(r, 6))(r, &v); n.repeat = (v >= 0 && v <= 2) ? v : 0; MdRel(r); }
                MdRel(pi);
            }
            void *tl = NULL; ((MdFn1)MDV(se, 8))(se, &tl);   /* GetTimelineProperties */
            if (tl) {
                LONGLONG s0 = MdI64(tl, 6), e0 = MdI64(tl, 7), p0 = MdI64(tl, 10), lu = MdI64(tl, 11);
                n.dur = e0 > s0 ? e0 - s0 : 0; n.pos = p0 > s0 ? p0 - s0 : 0;
                if (n.status == 4 && lu > 0) {   /* the app reported the position at "lu": a playing track has moved on since */
                    FILETIME ft; GetSystemTimeAsFileTime(&ft);
                    LONGLONG now = ((LONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime, el = now - lu;
                    if (el > 0 && el < 36000000000LL) n.pos += el;
                }
                if (n.dur && n.pos > n.dur) n.pos = n.dur;
                MdRel(tl);
            }
            void *op = NULL; ((MdFn1)MDV(se, 7))(se, &op);   /* TryGetMediaPropertiesAsync */
            void *pr = MdWait(op, 1500);
            if (pr) {
                void *h1 = NULL; ((MdFn1)MDV(pr, 6))(pr, &h1); MdHs(h1, n.title, 160);
                void *h2 = NULL; ((MdFn1)MDV(pr, 9))(pr, &h2); MdHs(h2, n.artist, 120);
                if (!n.artist[0]) { void *h3 = NULL; ((MdFn1)MDV(pr, 8))(pr, &h3); MdHs(h3, n.artist, 120); }
                WCHAR key[300]; wsprintfW(key, L"%s|%s|%s", n.app, n.title, n.artist);
                if (lstrcmpW(key, lastKey)) {   /* a new track: fetch its picture once */
                    GpBitmap *cv = MdLoadCover(pr, csor);
                    EnterCriticalSection(&g_mdCs);
                    GpBitmap *old = g_md.cover; g_md.cover = cv; g_md.coverVer++;
                    LeaveCriticalSection(&g_mdCs);
                    if (old) GdipDisposeImage(old);
                    lstrcpynW(lastKey, key, 300);
                }
                MdRel(pr);
            }
            MdRel(se);
        }
        EnterCriticalSection(&g_mdCs);
        GpBitmap *keep = g_md.cover; DWORD cv = g_md.coverVer;
        BOOL gone = !se;
        g_md = n; g_md.stamp = GetTickCount(); g_md.cover = gone ? NULL : keep; g_md.coverVer = cv;
        LeaveCriticalSection(&g_mdCs);
        if (gone) { if (keep) GdipDisposeImage(keep); lastKey[0] = 0; }
        for (int i = 0; i < (g_mdFast ? 8 : 20) && MD_WANT() && !g_mdCmd; i++) Sleep(50);
    }
    MdRel(mgr);
    EnterCriticalSection(&g_mdCs);
    GpBitmap *old = g_md.cover; ZeroMemory(&g_md, sizeof g_md);
    LeaveCriticalSection(&g_mdCs);
    if (old) GdipDisposeImage(old);
    InterlockedExchange(&g_mdRun, 0);
    return 0;
}
static void MdEnsure(void) {
    if (!g_mdCsInit) { InitializeCriticalSection(&g_mdCs); g_mdCsInit = TRUE; }
    if (g_mdRun || !MD_WANT()) return;
    if (InterlockedExchange(&g_mdRun, 1)) return;
    HANDLE t = CreateThread(NULL, 0, MdThread, NULL, 0, NULL);
    if (t) CloseHandle(t); else InterlockedExchange(&g_mdRun, 0);
}
static BOOL MdSnap(MdInfo *o) {   /* a copy without the picture; the position keeps running between polls */
    if (!g_mdCsInit) { ZeroMemory(o, sizeof *o); return FALSE; }
    EnterCriticalSection(&g_mdCs);
    *o = g_md; o->cover = NULL;
    LeaveCriticalSection(&g_mdCs);
    if (o->status == 4) { o->pos += (LONGLONG)(GetTickCount() - o->stamp) * 10000; if (o->dur && o->pos > o->dur) o->pos = o->dur; }
    return o->status != 0 || o->title[0];
}
static void MdCmd(int cmd, LONGLONG arg) {
    MdEnsure();
    if (!g_mdRun && cmd <= MDC_PREV) { MdPressKey(cmd == MDC_TOGGLE ? VK_MEDIA_PLAY_PAUSE : cmd == MDC_NEXT ? VK_MEDIA_NEXT_TRACK : VK_MEDIA_PREV_TRACK); return; }
    g_mdArg = arg; InterlockedExchange(&g_mdCmd, cmd);
}
static void MdDrawCover(GpGraphics *g, float x, float y, float s, float r) {   /* false = nothing drawn */
    if (!g_mdCsInit) return;
    EnterCriticalSection(&g_mdCs);
    if (g_md.cover) {
        GpPath *p = NULL;
        if (GdipCreatePath(0, &p) == 0 && p) { DrawRoundRectPath(p, x, y, s, s, r); GdipSetClipPath(g, p, 0); DrawImg(g, g_md.cover, x, y, s, s, FALSE); GdipResetClip(g); GdipDeletePath(p); }
    }
    LeaveCriticalSection(&g_mdCs);
}
static BOOL MdHasCover(void) { BOOL r = FALSE; if (g_mdCsInit) { EnterCriticalSection(&g_mdCs); r = g_md.cover != NULL; LeaveCriticalSection(&g_mdCs); } return r; }

/* ---- the app that plays: bring its window forward (or start it) ---- */
typedef struct { WCHAR stem[80]; WCHAR aumid[160]; HWND best; } MdWinQ;
static BOOL CALLBACK MdWinProc(HWND h, LPARAM lp) {
    MdWinQ *q = (MdWinQ *)lp;
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) || GetWindowTextLengthW(h) == 0) return TRUE;
    if (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    if (q->aumid[0]) { WCHAR wa[200]; WinAumid(h, wa, 200); if (wa[0] && !StrCmpIW(wa, q->aumid)) { q->best = h; return FALSE; } }
    WCHAR exe[MAX_PATH];
    if (!ExeOfWindow(h, exe)) return TRUE;
    WCHAR *fn = PathFindFileNameW(exe);
    if (!StrCmpNIW(fn, q->stem, lstrlenW(q->stem))) { q->best = h; return FALSE; }
    return TRUE;
}
static DWORD WINAPI MdFrontThread(LPVOID pv) {
    HWND w = (HWND)pv;
    Sleep(80);
    HardFront(w);
    return 0;
}
static void MdOpenSource(const WCHAR *aumid) {
    if (!aumid || !aumid[0]) return;
    MdWinQ q; ZeroMemory(&q, sizeof q);
    lstrcpynW(q.aumid, aumid, 160);
    if (!wcschr(aumid, L'!')) { lstrcpynW(q.stem, aumid, 80); WCHAR *d = StrRChrW(q.stem, NULL, L'.'); if (d && !StrCmpIW(d, L".exe")) *d = 0; }
    else {   /* a packaged app: its window belongs to ApplicationFrameHost or to the app's own exe named like the app */
        const WCHAR *a = wcschr(aumid, L'!') + 1; const WCHAR *d = StrRChrW(a, NULL, L'.'); lstrcpynW(q.stem, d ? d + 1 : a, 80);
    }
    if (q.stem[0]) EnumWindows(MdWinProc, (LPARAM)&q);
    if (!q.best) {   /* "Tencent.QQMusic" style ids: retry with the part after the last dot */
        WCHAR tail[80]; lstrcpynW(tail, q.stem, 80);
        WCHAR *d = StrRChrW(tail, NULL, L'.');
        if (d && d[1]) { lstrcpynW(q.stem, d + 1, 80); q.best = NULL; EnumWindows(MdWinProc, (LPARAM)&q); }
    }
    if (q.best) {
        if (IsIconic(q.best)) ShowWindowAsync(q.best, SW_RESTORE);
        ShowWindowAsync(q.best, SW_SHOW);
        HANDLE th = CreateThread(NULL, 0, MdFrontThread, q.best, 0, NULL);
        if (th) CloseHandle(th); else HardFront(q.best);
        return;
    }
    WCHAR cmd[260];
    wsprintfW(cmd, L"shell:AppsFolder\\%s", aumid);
    if ((INT_PTR)ShellExecuteW(NULL, L"open", cmd, NULL, NULL, SW_SHOWNORMAL) <= 32 && !wcschr(aumid, L'!'))
        ShellExecuteW(NULL, L"open", aumid, NULL, NULL, SW_SHOWNORMAL);
}
static void MdAppName(const WCHAR *aumid, WCHAR *out, int cch) {
    out[0] = 0;
    if (!aumid || !aumid[0]) return;
    const WCHAR *a = wcschr(aumid, L'!') ? wcschr(aumid, L'!') + 1 : aumid;
    const WCHAR *d = StrRChrW(a, NULL, L'.');
    lstrcpynW(out, (d && StrCmpIW(d, L".exe")) ? d + 1 : a, cch);
    WCHAR *e = StrRChrW(out, NULL, L'.'); if (e && !StrCmpIW(e, L".exe")) *e = 0;
    WCHAR *u = wcschr(out, L'_'); if (u) *u = 0;
    if (out[0] >= L'a' && out[0] <= L'z') out[0] = (WCHAR)(out[0] - 32);
}

/* ---- glyphs ---- */
static void MdTri(GpGraphics *g, ARGB c, float x0, float y0, float x1, float y1, float x2, float y2) {
    ShPt p[3] = { { x0, y0 }, { x1, y1 }, { x2, y2 } };
    GpPath *pa = NULL; GpBrush *b = NULL;
    if (GdipCreatePath(0, &pa) == 0 && pa) { GdipAddPathPolygon(pa, p, 3); if (GdipCreateSolidFill(c, &b) == 0 && b) { GdipFillPath(g, b, pa); GdipDeleteBrush(b); } GdipDeletePath(pa); }
}
static void MdGlyph(GpGraphics *g, int kind, float cx, float cy, float s, ARGB c) {   /* 0 play, 1 pause, 2 next, 3 prev */
    float u = s / 2.f;
    if (kind == 0) MdTri(g, c, cx - u * 0.52f, cy - u * 0.72f, cx - u * 0.52f, cy + u * 0.72f, cx + u * 0.78f, cy);
    else if (kind == 1) { FillRR(g, c, cx - u * 0.62f, cy - u * 0.70f, u * 0.44f, u * 1.4f, u * 0.12f); FillRR(g, c, cx + u * 0.18f, cy - u * 0.70f, u * 0.44f, u * 1.4f, u * 0.12f); }
    else if (kind == 2) { MdTri(g, c, cx - u * 0.70f, cy - u * 0.62f, cx - u * 0.70f, cy + u * 0.62f, cx + u * 0.34f, cy); FillRR(g, c, cx + u * 0.46f, cy - u * 0.62f, u * 0.28f, u * 1.24f, u * 0.08f); }
    else { MdTri(g, c, cx + u * 0.70f, cy - u * 0.62f, cx + u * 0.70f, cy + u * 0.62f, cx - u * 0.34f, cy); FillRR(g, c, cx - u * 0.74f, cy - u * 0.62f, u * 0.28f, u * 1.24f, u * 0.08f); }
}
static void MIcoMedia(GpGraphics *g, float cx, float cy, float s, ARGB c) {   /* a music note */
    GpPen *p = MiPen(c, s * 0.10f);
    GpBrush *b = NULL;
    if (GdipCreateSolidFill(c, &b) == 0 && b) { GdipFillEllipse(g, b, cx - s * 0.34f, cy + s * 0.10f, s * 0.30f, s * 0.24f); GdipFillEllipse(g, b, cx + s * 0.10f, cy + s * 0.02f, s * 0.30f, s * 0.24f); GdipDeleteBrush(b); }
    if (p) {
        GdipDrawLine(g, p, cx - s * 0.06f, cy + s * 0.22f, cx - s * 0.06f, cy - s * 0.32f);
        GdipDrawLine(g, p, cx + s * 0.38f, cy + s * 0.14f, cx + s * 0.38f, cy - s * 0.40f);
        GdipDrawLine(g, p, cx - s * 0.06f, cy - s * 0.32f, cx + s * 0.38f, cy - s * 0.40f);
        GdipDrawLine(g, p, cx - s * 0.06f, cy - s * 0.20f, cx + s * 0.38f, cy - s * 0.28f);
        GdipDeletePen(p);
    }
}
static void MdIcoShuffle(GpGraphics *g, float cx, float cy, float s, ARGB c) {
    GpPen *p = MiPen(c, s * 0.09f); if (!p) return;
    GdipDrawLine(g, p, cx - s * 0.40f, cy - s * 0.22f, cx - s * 0.10f, cy - s * 0.22f); GdipDrawLine(g, p, cx - s * 0.10f, cy - s * 0.22f, cx + s * 0.16f, cy + s * 0.22f); GdipDrawLine(g, p, cx + s * 0.16f, cy + s * 0.22f, cx + s * 0.34f, cy + s * 0.22f);
    GdipDrawLine(g, p, cx - s * 0.40f, cy + s * 0.22f, cx - s * 0.10f, cy + s * 0.22f); GdipDrawLine(g, p, cx - s * 0.10f, cy + s * 0.22f, cx + s * 0.16f, cy - s * 0.22f); GdipDrawLine(g, p, cx + s * 0.16f, cy - s * 0.22f, cx + s * 0.34f, cy - s * 0.22f);
    GdipDeletePen(p);
    MdTri(g, c, cx + s * 0.34f, cy - s * 0.34f, cx + s * 0.34f, cy - s * 0.10f, cx + s * 0.48f, cy - s * 0.22f);
    MdTri(g, c, cx + s * 0.34f, cy + s * 0.10f, cx + s * 0.34f, cy + s * 0.34f, cx + s * 0.48f, cy + s * 0.22f);
}
static void MdIcoRepeat(GpGraphics *g, float cx, float cy, float s, ARGB c, int mode) {
    GpPen *p = MiPen(c, s * 0.09f); if (!p) return;
    StrokeRR(g, c, s * 0.09f, cx - s * 0.40f, cy - s * 0.22f, s * 0.80f, s * 0.44f, s * 0.20f);
    GdipDeletePen(p);
    FillRR(g, g_dark ? ARGBC(255, 38, 39, 46) : ARGBC(255, 247, 248, 252), cx - s * 0.10f, cy - s * 0.30f, s * 0.20f, s * 0.12f, 0);
    MdTri(g, c, cx - s * 0.06f, cy - s * 0.34f, cx - s * 0.06f, cy - s * 0.10f, cx + s * 0.12f, cy - s * 0.22f);
    if (mode == 1) DrawCentered(g, L"1", g_fontBold, cx - s * 0.3f, cy - s * 0.3f, s * 0.6f, s * 0.6f, c);
}

/* ---- dock widget / status bar item ---- */
static void DrawMediaWidget(GpGraphics *g, float x, float y, float w, float h) {
    MdEnsure();
    MdInfo m; BOOL have = MdSnap(&m);
    ARGB c = WFg(SlimInkDark() ? ARGBC(232, 30, 32, 40) : ARGBC(235, 245, 245, 250)), ac = UiAccent();
    BOOL playing = have && m.status == 4;
    WCHAR line[320];
    if (have && m.title[0]) {
        if (m.artist[0]) wsprintfW(line, L"%s  -  %s", m.title, m.artist);
        else lstrcpynW(line, m.title, 320);
    } else lstrcpynW(line, L"未在播放", 320);
    /* Slim's slim media strip: note + one line of metadata + prev / play-pause / next. */
    float pad = h * 0.26f;
    if (pad < (float)Sc(8)) pad = (float)Sc(8);
    float tx;
    if (have && MdHasCover()) {
        float cs = h * 0.72f;
        MdDrawCover(g, x + pad, y + (h - cs) * 0.5f, cs, cs * 0.22f);
        tx = x + pad + cs + (float)Sc(8);
    } else {
        float ns = h * 0.42f;
        MIcoMedia(g, x + pad + ns * 0.52f, y + h * 0.5f, ns, have ? (playing ? ac : WithA(c, 0.80f)) : WithA(c, 0.55f));
        tx = x + pad + ns * 1.10f + (float)Sc(6);
    }
    float btn = h * 0.78f, btnsW = btn * 3.f;
    float bx0 = x + w - pad - btnsW, cy = y + h * 0.5f;
    for (int k = 0; k < 3; k++) {
        int kind = k == 0 ? 3 : k == 1 ? (playing ? 1 : 0) : 2;
        ARGB bc = k == 1 ? (have ? (playing ? ac : WithA(c, 0.92f)) : WithA(c, 0.38f))
                         : (have ? WithA(c, 0.86f) : WithA(c, 0.38f));
        MdGlyph(g, kind, bx0 + btn * (k + 0.5f), cy, h * 0.30f, bc);
    }
    float tw = bx0 - (float)Sc(6) - tx;
    if (tw > 4) DrawTextBox(g, line, g_font, tx, y + (float)Sc(1), tw, h, have ? c : WithA(c, 0.62f), TRUE);
}
/* The album cover is a launcher for the app that is playing: single click there is a no-op and a
   double-click brings that player forward (see WM_LBUTTONDBLCLK in DockProc). The text area toggles
   play/pause; the three right-hand glyphs are prev / play-pause / next. Right-click still opens the
   widget menu. */
static BOOL MdCoverAt(float lx, float h) {
    float pad = h * 0.26f;
    if (pad < (float)Sc(8)) pad = (float)Sc(8);
    float cs = h * 0.72f;
    return MdHasCover() && lx >= pad - 2.f && lx <= pad + cs + 2.f;
}
static BOOL MdWidgetDoubleClick(float lx, float w, float h) {
    (void)w;
    if (!MdCoverAt(lx, h)) return FALSE;
    MdInfo m;
    if (MdSnap(&m) && m.app[0]) { MdOpenSource(m.app); return TRUE; }
    return FALSE;
}
static BOOL MdWidgetClick(float lx, float w, float h) {
    (void)w;
    float pad = h * 0.26f;
    float btn = h * 0.78f, bx0 = w - pad - btn * 3.f;
    if (MdCoverAt(lx, h)) return TRUE;   /* cover: hover hint only; double-click opens the player */
    if (lx >= bx0 && lx < bx0 + btn * 3.f) {
        int k = (int)((lx - bx0) / btn);
        if (k < 0) k = 0;
        if (k > 2) k = 2;
        MdCmd(k == 0 ? MDC_PREV : (k == 2 ? MDC_NEXT : MDC_TOGGLE), 0);
    } else MdCmd(MDC_TOGGLE, 0);
    return TRUE;
}

/* ---- pop-up ---- */
typedef struct { RECT r; int id; } MdHit;
typedef struct { MdHit hit[16]; int nh, drag, vol, hover; BOOL mute; float seek; WCHAR dev[64]; DWORD devTick; CcU cu; } MdU;
enum { MH_PLAY = 1, MH_NEXT, MH_PREV, MH_SHUF, MH_REP, MH_PROG, MH_VOL, MH_MUTE, MH_DEV, MH_APP };
static void MdAdd(MdU *u, int id, float x, float y, float w, float h) { if (u->nh < 16) { u->hit[u->nh].id = id; SetRect(&u->hit[u->nh].r, (int)x, (int)y, (int)(x + w), (int)(y + h)); u->nh++; } }
static int MdHitAt(MdU *u, int x, int y) { for (int i = u->nh - 1; i >= 0; i--) if (x >= u->hit[i].r.left && x < u->hit[i].r.right && y >= u->hit[i].r.top && y < u->hit[i].r.bottom) return i; return -1; }
static void MdFmtTime(LONGLONG t, WCHAR *o) { int s = (int)(t / 10000000LL); if (s < 0) s = 0; if (s >= 3600) wsprintfW(o, L"%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); else wsprintfW(o, L"%d:%02d", s / 60, s % 60); }
static void MdDraw(PopCtx *c, GpGraphics *g) {
    MdU *u = (MdU *)c->u;
    BOOL mdDark = AppearanceDark(cfg.widgetAppearance);   /* follow the pop-up material, not the Dock wallpaper brightness */
    ARGB tc = mdDark ? ARGBC(255, 242, 242, 246) : ARGBC(255, 28, 28, 34), sub = mdDark ? ARGBC(255, 150, 154, 168) : ARGBC(255, 112, 116, 130), ac = UiAccent();
    ARGB track = mdDark ? ARGBC(60, 255, 255, 255) : ARGBC(40, 0, 0, 0);
    float x0 = (float)(PM + Sc(18)), cw = (float)(c->W - 2 * PM - Sc(36)), y = (float)(PM + Sc(16));
    MdInfo m; BOOL have = MdSnap(&m);
    u->nh = 0;
    float cs = (float)Sc(96);
    if (have && MdHasCover()) MdDrawCover(g, x0, y, cs, (float)Sc(14));
    else { FillRR(g, mdDark ? ARGBC(255, 52, 54, 64) : ARGBC(255, 226, 229, 238), x0, y, cs, cs, (float)Sc(14)); MIcoMedia(g, x0 + cs / 2, y + cs / 2, cs * 0.5f, sub); }
    float tx = x0 + cs + Sc(14), tw = cw - cs - Sc(14);
    DrawTextBox(g, have && m.title[0] ? m.title : L"没有正在播放的内容", g_fontBold, tx, y + Sc(4), tw, (float)Sc(26), tc, TRUE);
    DrawTextBox(g, m.artist[0] ? m.artist : (have ? L"" : L"打开音乐或视频后会显示在这里"), g_font, tx, y + Sc(30), tw, (float)Sc(24), sub, TRUE);
    WCHAR an[80]; MdAppName(m.app, an, 80);
    if (an[0]) {   /* the app that plays: click opens it */
        float bh = (float)Sc(26), bw2 = TextWidth(g, an, g_font) + Sc(26); if (bw2 > tw) bw2 = tw;
        BOOL hv = u->hover == MH_APP;
        FillRR(g, hv ? WithA(ac, 0.28f) : WithA(ac, 0.14f), tx, y + cs - bh, bw2, bh, bh / 2);
        DrawCentered(g, an, g_font, tx, y + cs - bh, bw2, bh, ac);
        MdAdd(u, MH_APP, tx, y + cs - bh, bw2, bh);
    }
    y += cs + Sc(16);
    /* progress */
    float py = y + Sc(8), ph = (float)Sc(6);
    double fr = (m.dur > 0) ? (double)m.pos / (double)m.dur : 0.0;
    if (u->drag == 1) fr = u->seek;
    if (fr < 0) fr = 0; if (fr > 1) fr = 1;
    FillRR(g, track, x0, py, cw, ph, ph / 2);
    if (m.dur > 0) { FillRR(g, tc, x0, py, (float)(cw * fr) < ph ? ph : (float)(cw * fr), ph, ph / 2); FillRR(g, tc, x0 + (float)(cw * fr) - Sc(5), py + ph / 2 - Sc(5), (float)Sc(10), (float)Sc(10), (float)Sc(5)); }
    MdAdd(u, MH_PROG, x0 - Sc(6), py - Sc(8), cw + Sc(12), ph + Sc(16));
    WCHAR t1[16], t2[16]; MdFmtTime(m.dur > 0 ? (LONGLONG)(fr * m.dur) : 0, t1); MdFmtTime(m.dur, t2);
    DrawTextBox(g, t1, g_font, x0, py + Sc(10), cw * 0.5f, (float)Sc(20), sub, TRUE);
    DrawTextBoxR(g, m.dur > 0 ? t2 : L"--:--", g_font, x0 + cw * 0.5f, py + Sc(10), cw * 0.5f, (float)Sc(20), sub);
    y += Sc(46);
    /* transport */
    float cy = y + Sc(26), step = cw / 5.f, bx = x0 + step / 2;
    ARGB cOn = ac, cOff = have ? tc : WithA(tc, 0.4f);
    MdIcoShuffle(g, bx, cy, (float)Sc(22), m.shuffle ? cOn : cOff); MdAdd(u, MH_SHUF, bx - step / 2, cy - Sc(24), step, (float)Sc(48));
    MdGlyph(g, 3, bx + step, cy, (float)Sc(24), cOff); MdAdd(u, MH_PREV, bx + step / 2, cy - Sc(24), step, (float)Sc(48));
    float pr = (float)Sc(26);
    FillRR(g, u->hover == MH_PLAY ? WithA(ac, 0.88f) : ac, bx + step * 2 - pr, cy - pr, pr * 2, pr * 2, pr);
    MdGlyph(g, m.status == 4 ? 1 : 0, bx + step * 2, cy, (float)Sc(24), UiOnAccent()); MdAdd(u, MH_PLAY, bx + step * 1.5f, cy - Sc(28), step, (float)Sc(56));
    MdGlyph(g, 2, bx + step * 3, cy, (float)Sc(24), cOff); MdAdd(u, MH_NEXT, bx + step * 2.5f, cy - Sc(24), step, (float)Sc(48));
    MdIcoRepeat(g, bx + step * 4, cy, (float)Sc(22), m.repeat ? cOn : cOff, m.repeat); MdAdd(u, MH_REP, bx + step * 3.5f, cy - Sc(24), step, (float)Sc(48));
    y += Sc(64);
    /* volume + mute */
    if (u->drag != 2) { int v = CcVolGet(); if (v >= 0) u->vol = v; u->mute = CcMuteGet(); }
    float vy = y + Sc(14), vh = (float)Sc(6), vx = x0 + Sc(34), vw = cw - Sc(34) - Sc(40);
    if (u->mute) MIcoVolMute(g, x0 + Sc(12), vy + vh / 2, (float)Sc(22), u->hover == MH_MUTE ? ac : tc); else MIcoVol(g, x0 + Sc(12), vy + vh / 2, (float)Sc(22), u->hover == MH_MUTE ? ac : tc);
    MdAdd(u, MH_MUTE, x0 - Sc(4), vy - Sc(12), (float)Sc(34), (float)Sc(30));
    float vf = u->mute ? 0.f : u->vol / 100.f;
    FillRR(g, track, vx, vy, vw, vh, vh / 2);
    FillRR(g, tc, vx, vy, vf * vw < vh ? vh : vf * vw, vh, vh / 2);
    FillRR(g, tc, vx + vf * vw - Sc(5), vy + vh / 2 - Sc(5), (float)Sc(10), (float)Sc(10), (float)Sc(5));
    MdAdd(u, MH_VOL, vx - Sc(6), vy - Sc(10), vw + Sc(12), vh + Sc(20));
    WCHAR vt[8]; wsprintfW(vt, L"%d", u->mute ? 0 : u->vol);
    DrawTextBoxR(g, vt, g_font, vx + vw + Sc(4), vy - Sc(8), (float)Sc(36), (float)Sc(22), sub);
    y += Sc(46);
    /* output device */
    if (!u->dev[0] || GetTickCount() - u->devTick > 3000) { CcAudioDefaultName(u->dev, 64); u->devTick = GetTickCount(); }
    float dh = (float)Sc(34);
    FillRR(g, u->hover == MH_DEV ? WithA(tc, 0.12f) : WithA(tc, 0.06f), x0, y, cw, dh, (float)Sc(10));
    MIcoVol(g, x0 + Sc(18), y + dh / 2, (float)Sc(18), sub);
    DrawTextBox(g, u->dev[0] ? u->dev : L"输出设备", g_font, x0 + Sc(36), y, cw - Sc(70), dh, tc, TRUE);
    DrawTextBoxR(g, L"›", g_font, x0 + cw - Sc(30), y, (float)Sc(22), dh, sub);
    MdAdd(u, MH_DEV, x0, y, cw, dh);
}
static void MdMv(PopCtx *c, int x, int y) {
    MdU *u = (MdU *)c->u;
    int i = MdHitAt(u, x, y); u->hover = i >= 0 ? u->hit[i].id : 0;
    if (u->drag) {
        for (int k = 0; k < u->nh; k++) if (u->hit[k].id == (u->drag == 1 ? MH_PROG : MH_VOL)) {
            RECT r = u->hit[k].r; float l = (float)r.left + (u->drag == 1 ? Sc(6) : Sc(6)), w = (float)(r.right - r.left) - Sc(12);
            float f = (x - l) / w; if (f < 0) f = 0; if (f > 1) f = 1;
            if (u->drag == 1) u->seek = f; else { u->vol = (int)(f * 100 + 0.5f); u->mute = FALSE; CcMuteSet(FALSE); CcVolumeSet(u->vol); }
        }
    }
}
static void MdDn(PopCtx *c, int x, int y) {
    MdU *u = (MdU *)c->u;
    int i = MdHitAt(u, x, y); if (i < 0) return;
    int id = u->hit[i].id;
    if (id == MH_PROG) { MdInfo m; MdSnap(&m); if (m.dur > 0) { u->drag = 1; MdMv(c, x, y); } }
    else if (id == MH_VOL) { u->drag = 2; MdMv(c, x, y); }
}
static void MdUp(PopCtx *c, int x, int y) {
    MdU *u = (MdU *)c->u;
    int was = u->drag; u->drag = 0;
    if (was == 1) { MdInfo m; MdSnap(&m); MdCmd(MDC_SEEK, (LONGLONG)(u->seek * (double)m.dur)); return; }
    if (was == 2) return;
    int i = MdHitAt(u, x, y); if (i < 0) return;
    switch (u->hit[i].id) {
    case MH_PLAY: MdCmd(MDC_TOGGLE, 0); break;
    case MH_NEXT: MdCmd(MDC_NEXT, 0); break;
    case MH_PREV: MdCmd(MDC_PREV, 0); break;
    case MH_SHUF: MdCmd(MDC_SHUFFLE, 0); break;
    case MH_REP: MdCmd(MDC_REPEAT, 0); break;
    case MH_MUTE: u->mute = !u->mute; CcMuteSet(u->mute); break;
    case MH_DEV: CcAudioMenu(&u->cu, c); u->dev[0] = 0; break;
    case MH_APP: { MdInfo m; MdSnap(&m); MdOpenSource(m.app); c->done = 1; break; }
    }
}
static void MdWheel(PopCtx *c, int dir) { (void)c; int v = CcVolGet(); if (v < 0) return; CcMuteSet(FALSE); CcVolumeSet(v - dir * 4); }
static void ShowMediaPopup(void) {
    if (GetTickCount() - g_popupClosedTick < 350) return;
    MdU *u = (MdU *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(MdU));
    PopCtx *c = (PopCtx *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(PopCtx));
    if (!u || !c) { if (u) HeapFree(GetProcessHeap(), 0, u); if (c) HeapFree(GetProcessHeap(), 0, c); return; }
    u->vol = CcVolGet(); if (u->vol < 0) u->vol = 50;
    c->u = u; c->draw = MdDraw; c->mv = MdMv; c->dn = MdDn; c->up = MdUp; c->wheel = MdWheel; c->live = TRUE; c->liveInterval = 120;
    c->own = TRUE; c->mFrost = cfg.mdMat == 0; c->mBlur = cfg.mdBlur; c->mOp = cfg.mdOp;
    InterlockedExchange(&g_mdFast, 1); MdEnsure();
    PopRun(&g_wScr[W_MEDIA], Sc(360), Sc(420), c);
    InterlockedExchange(&g_mdFast, 0);
    HeapFree(GetProcessHeap(), 0, c);
    HeapFree(GetProcessHeap(), 0, u);
}

/* ======================= Lite: top Dynamic-Island media capsule =======================
   A separate small layered window at the top centre of the Dock's monitor. It is a
   glanceable surface only (cover / title / artist / live equaliser) and uses the same
   live GlassDraw frosted material as the Dock. Clicking it opens the Control Centre,
   which now carries the compact media transport / seek controls. */
#define ISL_CLASS L"MiniDockMediaIsland"
static HWND g_islHwnd;
static Canvas g_islCv;
static int g_islW, g_islH, g_islX, g_islY;
static BOOL g_islHover, g_islShown;
static UINT g_islTimerMs;
static FrostSnap g_islFrost;
static DWORD g_islFrostTick;
static int g_islFrostX, g_islFrostY, g_islFrostW, g_islFrostH;
static unsigned g_islFrostHash;
/* Grab the desktop right behind the island for its frosted glass. Keep the island out of
   its own backdrop with WDA_EXCLUDEFROMCAPTURE; the snapshot is refreshed at Dock's cadence. */
static void IslandFrostEnsure(HWND h, int x, int y, int W, int H) {
    if (EcoActive() || cfg.bgMode != 2) {
        if (g_islFrost.gp) { FrostSnapFree(&g_islFrost); g_islFrostW = g_islFrostH = 0; }
        return;
    }
    DWORD now = GetTickCount();
    if (g_islFrost.gp && g_islFrostW == W && g_islFrostH == H && g_islFrostX == x && g_islFrostY == y && now - g_islFrostTick < 300) return;
    RECT r = { x, y, x + W, y + H };
    BOOL ex = SetWindowDisplayAffinity(h, 0x00000011) != 0;
    g_glSurf = GS_ISLAND;   /* same Liquid Glass filter, tint and opacity as the Dock */
    BOOL ok = FrostSnapGrab(&g_islFrost, &r);
    g_glSurf = GS_NONE;
    if (ex) SetWindowDisplayAffinity(h, 0);
    if (ok) {
        unsigned hs = 2166136261u;
        const BYTE *p = g_islFrost.bits;
        for (int i = 0; i < g_islFrost.w * g_islFrost.h * 4; i += 4) {
            hs = (hs ^ p[i]) * 16777619u; hs = (hs ^ p[i + 1]) * 16777619u;
            hs = (hs ^ p[i + 2]) * 16777619u;
        }
        if (hs != g_islFrostHash) { g_islFrostHash = hs; GlassInvalidate(); }
        g_islFrostX = x; g_islFrostY = y; g_islFrostW = W; g_islFrostH = H; g_islFrostTick = now;
    }
}
static int IslandDesiredW(GpGraphics *g, MdInfo *m, BOOL have) {
    if (!have || !m->title[0]) return Sc(196);
    float tw = m->title[0] ? TextWidth(g, m->title, g_fontBold) : 0.f;
    if (tw < (float)Sc(104)) tw = (float)Sc(104);
    if (tw > (float)Sc(236)) tw = (float)Sc(236);
    int w = Sc(8) + Sc(34) + Sc(10) + (int)tw + Sc(12) + Sc(18) + Sc(8);
    if (w < Sc(220)) w = Sc(220);
    if (w > Sc(336)) w = Sc(336);
    return w;
}
static BOOL IslandSetSize(int W, int H) {
    if (g_islCv.g && W == g_islW && H == g_islH) return TRUE;
    Canvas next; ZeroMemory(&next, sizeof next);
    if (!CanvasNew(&next, W, H)) return FALSE;
    Canvas old = g_islCv; g_islCv = next; g_islW = W; g_islH = H; CanvasFree(&old);
    return TRUE;
}
static void IslandPaint(HWND h, MdInfo *m, BOOL have) {
    if (!g_islCv.g) return;
    GpGraphics *g = g_islCv.g;
    float W = (float)g_islW, H = (float)g_islH, rad = (float)Sc(22);
    if (rad > H * 0.5f) rad = H * 0.5f;
    GdipGraphicsClear(g, 0);
    /* Real frosted glass: the live desktop behind the island, same GlassDraw material and
       the same tint as Dock (no extra dark wash). */
    if (cfg.bgMode == 2 && g_islFrost.gp) {
        FrostSnapPaint(g, &g_islFrost, 0.f, 0.f, W, H, rad, 1.f);
        /* Keep the island readable over a bright wallpaper, the same light/dark scrim
           the other live-glass surfaces use. Without this the 31% glass vanishes. */
        LgScrim(g, &g_islFrost, 0.f, 0.f, W, H, rad, g_dark);
    } else {
        /* same fallback gradient and opacity as the Dock bar */
        float op = cfg.opacity / 100.f;
        if (op > 0.f) DrawGrad(g, 0.f, 0.f, W, H, rad, op);
        else FillRR(g, ARGBC(4, 0, 0, 0), 0.f, 0.f, W, H, rad);
    }
    if (cfg.border) {
        ARGB bc = cfg.borderColor >= 0 ? ARGBC(230, GetRValue(cfg.borderColor), GetGValue(cfg.borderColor), GetBValue(cfg.borderColor))
                                       : (g_dark ? ARGBC(120, 255, 255, 255) : ARGBC(95, 0, 0, 0));
        float bwid = (float)(cfg.borderWidth < 1 ? 1 : Pxs(cfg.borderWidth));
        StrokeRR(g, bc, bwid, 0.5f, 0.5f, W - 1.f, H - 1.f, rad - 0.5f);
    }
    if (g_islHover) FillRR(g, ARGBC(16, 255, 255, 255), 1.f, 1.f, W - 2.f, H - 2.f, rad - 1.f);
    int pad = Sc(6);
    ARGB accent = CcAccent();
    if (!have) {
        float ns = (float)Sc(22);
        MIcoMedia(g, (float)pad + ns * 0.55f, H * 0.5f, ns, ARGBC(220, 176, 200, 224));
        DrawTextBox(g, L"未在播放", g_font, (float)pad + Sc(27), 0.f, W - (float)pad - Sc(27) - (float)Sc(8), H, ARGBC(210, 214, 228, 242), TRUE);
        return;
    }
    float cs = (float)(g_islH - 2 * pad);
    float x0 = (float)pad, cy = H * 0.5f;
    if (MdHasCover()) MdDrawCover(g, x0, (H - cs) * 0.5f, cs, cs * 0.30f);
    else {
        FillRR(g, ARGBC(255, 44, 68, 98), x0, (H - cs) * 0.5f, cs, cs, cs * 0.30f);
        MIcoMedia(g, x0 + cs * 0.5f, cy, cs * 0.62f, accent);
    }
    float barW = (float)Sc(3), barGap = (float)Sc(2);
    float barsW = barW * 4.f + barGap * 3.f;
    float bx = W - (float)pad - barsW;
    float tx = x0 + cs + (float)Sc(10), tw = bx - (float)Sc(12) - tx;
    if (tw < (float)Sc(24)) tw = (float)Sc(24);
    DrawTextBox(g, m->title[0] ? m->title : L"正在播放", g_fontBold, tx, cy - (float)Sc(20), tw, (float)Sc(20), ARGBC(255, 246, 248, 252), TRUE);
    DrawTextBox(g, m->artist[0] ? m->artist : L"未知艺术家", g_font, tx, cy + (float)Sc(2), tw, (float)Sc(16), ARGBC(195, 172, 186, 206), TRUE);
    BOOL playing = m->status == 4;
    DWORD t = GetTickCount();
    for (int i = 0; i < 4; i++) {
        float amp;
        if (playing) {
            float a = sinf((float)t * 0.0085f * (1.f + i * 0.13f) + i * 1.7f);
            float b = sinf((float)t * 0.021f + i * 0.9f);
            amp = 0.32f + 0.54f * (0.5f + 0.5f * a) + 0.14f * b;
        } else {
            static const float idle[4] = { 0.34f, 0.55f, 0.42f, 0.30f };
            amp = idle[i];
        }
        if (amp < 0.18f) amp = 0.18f;
        if (amp > 1.f) amp = 1.f;
        float bh = (float)Sc(18) * amp;
        ARGB bc = playing ? accent : ARGBC(170, 152, 176, 200);
        FillRR(g, bc, bx + i * (barW + barGap), cy - bh * 0.5f, barW, bh, barW * 0.5f);
    }
}
static void IslandPaintNow(HWND h) {
    MdEnsure();
    MdInfo m; BOOL have = MdSnap(&m);
    int H = Sc(46);
    int W = IslandDesiredW(g_islCv.g, &m, have);
    if (!IslandSetSize(W, H)) return;
    int mx = (g_mi.rcMonitor.left + g_mi.rcMonitor.right - g_islW) / 2;
    int my = g_mi.rcMonitor.top + Sc(8);
    if (mx != g_islX || my != g_islY || !IsWindowVisible(h)) {
        g_islX = mx; g_islY = my;
        SetWindowPos(h, HWND_TOPMOST, mx, my, g_islW, g_islH, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    IslandFrostEnsure(h, mx, my, g_islW, g_islH);
    IslandPaint(h, &m, have);
    CanvasPresentA(&g_islCv, h, mx, my, 255);
}
static void IslandTick(HWND h) {
    if (!g_islCv.g) return;
    /* Follow the Dock: the island goes away with it (manual hide, maximise auto-hide, full-screen peek)
       and comes back when the Dock slides back in. */
    BOOL want = cfg.islandW && cfg.mediaW && !gFsTgt && !gFsHidden && !gForceHide && !gHideTgt && HideAmt() < 0.5f;
    if (!want) {
        if (g_islFrost.gp) { FrostSnapFree(&g_islFrost); g_islFrostW = g_islFrostH = 0; }
        if (g_islShown) { ShowWindow(h, SW_HIDE); g_islShown = FALSE; }
        if (!cfg.islandW) {
            if (g_islTimerMs != 0) { g_islTimerMs = 0; KillTimer(h, 1); }
            return;
        }
        if (g_islTimerMs != 120) { g_islTimerMs = 120; SetTimer(h, 1, g_islTimerMs, NULL); }
        return;
    }
    if (!g_islShown) g_islShown = TRUE;
    IslandPaintNow(h);
    MdInfo m; BOOL have = MdSnap(&m);
    UINT wantMs = (have && m.status == 4 && !EcoActive()) ? (UINT)AnimInterval() : 240;
    if (wantMs != g_islTimerMs) { g_islTimerMs = wantMs; SetTimer(h, 1, wantMs, NULL); }
}
static void IslandApplyEnabled(void) {
    if (!g_islHwnd) return;
    if (cfg.islandW) {
        if (g_islTimerMs == 0) { g_islTimerMs = 120; SetTimer(g_islHwnd, 1, g_islTimerMs, NULL); }
        IslandTick(g_islHwnd);
    } else {
        if (g_islFrost.gp) { FrostSnapFree(&g_islFrost); g_islFrostW = g_islFrostH = 0; }
        if (g_islShown) { ShowWindow(g_islHwnd, SW_HIDE); g_islShown = FALSE; }
        if (g_islTimerMs != 0) { g_islTimerMs = 0; KillTimer(g_islHwnd, 1); }
    }
}
static LRESULT CALLBACK IslandProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SETCURSOR: SetCursor(LoadCursor(NULL, IDC_HAND)); return TRUE;
    case WM_MOUSEMOVE:
        if (!g_islHover) {
            g_islHover = TRUE;
            TRACKMOUSEEVENT tme; ZeroMemory(&tme, sizeof tme); tme.cbSize = sizeof tme; tme.dwFlags = TME_LEAVE; tme.hwndTrack = h; TrackMouseEvent(&tme);
            IslandPaintNow(h);
        }
        return 0;
    case WM_MOUSELEAVE:
        g_islHover = FALSE; IslandPaintNow(h); return 0;
    case WM_LBUTTONUP:
    case WM_RBUTTONUP: {
        RECT r; if (GetWindowRect(h, &r)) ShowCtrlCenterAnchored(&r);
        return 0;
    }
    case WM_TIMER: if (w == 1) IslandTick(h); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void IslandInit(void) {
    static BOOL reg;
    if (!reg) {
        WNDCLASSW wc; ZeroMemory(&wc, sizeof wc);
        wc.lpfnWndProc = IslandProc; wc.hInstance = g_inst; wc.lpszClassName = ISL_CLASS; wc.hCursor = LoadCursor(NULL, IDC_HAND);
        RegisterClassW(&wc); reg = TRUE;
    }
    int W = Sc(196), H = Sc(46);
    if (!IslandSetSize(W, H)) return;
    g_islHwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, ISL_CLASS, L"", WS_POPUP, 0, 0, W, H, NULL, NULL, g_inst, NULL);
    if (!g_islHwnd) { CanvasFree(&g_islCv); return; }
    g_islTimerMs = 240; SetTimer(g_islHwnd, 1, g_islTimerMs, NULL);
    IslandTick(g_islHwnd);
}
