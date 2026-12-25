/* ======================= v2.9.6: desktop boxes (桌面盒子) =======================
   A box gathers desktop files / folders in one card. Gathered items are hidden on the desktop (the hidden attribute) and shown again when taken out.
   A box has tabs (pages), each tab a list of paths or one mapped folder. Settings live in [DcBox] of the ini: c<cid> = box line, c<cid>T<n> = tab line. */
#include <wincrypt.h>
#define BX_MAX 32
#define BX_TABS 8
#define BX_ITEMS 400
typedef struct {
    DWORD cid; int used;
    WCHAR name[40]; int color, cols, rows, sort, showExt, view, click1, collOn, collapsed, isz, cur, prevSize;
    int ntab; WCHAR tname[BX_TABS][24]; int tcol[BX_TABS]; WCHAR tmap[BX_TABS][MAX_PATH];
    WCHAR **it[BX_TABS]; int n[BX_TABS];
    WCHAR pw[65], qq[60], qa[65]; BOOL unlocked;
    int scroll, lastItem; DWORD lastTick, mapTick;
} BoxSt;
static BoxSt g_bx[BX_MAX];
static int g_bxAddSize = -1;   /* DcAddCard: size of the card to create (-1 = the kind's default) */
static const int g_bxCol[] = { -1, 0x0A84FF, 0x30B0C7, 0x30D158, 0xFFD60A, 0xFF9F0A, 0xFF453A, 0xFF6482, 0xBF5AF2, 0x8E8E93 };
static const WCHAR *g_bxColN[] = { L"默认", L"蓝", L"青", L"绿", L"黄", L"橙", L"红", L"粉", L"紫", L"灰" };
static void BxKey(DWORD cid, const WCHAR *suf, WCHAR *o) { wsprintfW(o, L"c%08X%s", cid, suf); }
static void BxHash(DWORD cid, const WCHAR *txt, WCHAR *out) {
    HCRYPTPROV pv = 0; HCRYPTHASH hh = 0; BYTE d[32]; DWORD n = 32; WCHAR salt[24]; out[0] = 0;
    wsprintfW(salt, L"MDBox%08X", cid);
    if (!CryptAcquireContextW(&pv, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return;
    if (CryptCreateHash(pv, CALG_SHA_256, 0, 0, &hh)) {
        CryptHashData(hh, (BYTE *)salt, lstrlenW(salt) * 2, 0); CryptHashData(hh, (BYTE *)txt, lstrlenW(txt) * 2, 0);
        if (CryptGetHashParam(hh, HP_HASHVAL, d, &n, 0)) for (int i = 0; i < 32; i++) wsprintfW(out + i * 2, L"%02x", d[i]);
        CryptDestroyHash(hh);
    }
    CryptReleaseContext(pv, 0);
}
static BOOL BxOnDesktop(const WCHAR *p) {
    WCHAR d[MAX_PATH], par[MAX_PATH]; lstrcpynW(par, p, MAX_PATH); PathRemoveFileSpecW(par);
    if (SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, d) == S_OK && !lstrcmpiW(par, d)) return TRUE;
    if (SHGetFolderPathW(NULL, CSIDL_COMMON_DESKTOPDIRECTORY, NULL, 0, d) == S_OK && !lstrcmpiW(par, d)) return TRUE;
    return FALSE;
}
static void BxHide(const WCHAR *p, BOOL hide) {   /* gathered desktop items disappear from the desktop (and come back) */
    if (!BxOnDesktop(p)) return;
    DWORD a = GetFileAttributesW(p); if (a == INVALID_FILE_ATTRIBUTES) return;
    SetFileAttributesW(p, hide ? (a | FILE_ATTRIBUTE_HIDDEN) : (a & ~FILE_ATTRIBUTE_HIDDEN));
}
static void BxFreeTab(BoxSt *b, int t) { if (b->it[t]) { for (int i = 0; i < b->n[t]; i++) HeapFree(GetProcessHeap(), 0, b->it[t][i]); HeapFree(GetProcessHeap(), 0, b->it[t]); b->it[t] = NULL; } b->n[t] = 0; }
static BOOL BxAdd(BoxSt *b, int t, const WCHAR *p, BOOL hide) {
    if (!b->it[t]) b->it[t] = (WCHAR **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR *) * BX_ITEMS);
    if (!b->it[t] || b->n[t] >= BX_ITEMS || b->tmap[t][0]) return FALSE;
    for (int i = 0; i < b->n[t]; i++) if (!lstrcmpiW(b->it[t][i], p)) return FALSE;
    WCHAR *c = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (lstrlenW(p) + 1) * 2); if (!c) return FALSE;
    lstrcpyW(c, p); b->it[t][b->n[t]++] = c;
    if (hide) BxHide(p, TRUE);
    return TRUE;
}
static void BxDel(BoxSt *b, int t, int i, BOOL unhide) {
    if (i < 0 || i >= b->n[t]) return;
    if (unhide) BxHide(b->it[t][i], FALSE);
    HeapFree(GetProcessHeap(), 0, b->it[t][i]);
    for (int k = i; k + 1 < b->n[t]; k++) b->it[t][k] = b->it[t][k + 1];
    b->n[t]--;
}
static void BxSave(BoxSt *b) {
    WCHAR k[24], v[1400]; BxKey(b->cid, L"", k);
    wsprintfW(v, L"%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%s|%s|%s", b->name, b->color, b->cols, b->rows, b->sort, b->showExt, b->view, b->click1, b->collOn, b->isz, b->cur, b->ntab, b->pw, b->qq, b->qa);
    WritePrivateProfileStringW(L"DcBox", k, v, g_ini);
    WCHAR *buf = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 65536 * 2); if (!buf) return;
    for (int t = 0; t < BX_TABS; t++) {
        BxKey(b->cid, L"T", k); wsprintfW(k + lstrlenW(k), L"%d", t);
        if (t >= b->ntab) { WritePrivateProfileStringW(L"DcBox", k, NULL, g_ini); continue; }
        int o = wsprintfW(buf, L"%s|%d|%s", b->tname[t], b->tcol[t], b->tmap[t]);
        for (int i = 0; i < b->n[t] && o < 64000 - MAX_PATH; i++) o += wsprintfW(buf + o, L"|%s", b->it[t][i]);
        WritePrivateProfileStringW(L"DcBox", k, buf, g_ini);
    }
    HeapFree(GetProcessHeap(), 0, buf);
}
static BoxSt *BxGet(DWORD cid) {
    BoxSt *fr = NULL;
    for (int i = 0; i < BX_MAX; i++) { if (g_bx[i].used && g_bx[i].cid == cid) return &g_bx[i]; if (!g_bx[i].used && !fr) fr = &g_bx[i]; }
    if (!fr) return NULL;
    ZeroMemory(fr, sizeof *fr); fr->used = 1; fr->cid = cid;
    lstrcpyW(fr->name, L"桌面盒子"); fr->color = -1; fr->click1 = 1; fr->collOn = 1; fr->isz = 40; fr->ntab = 1; lstrcpyW(fr->tname[0], L"全部"); fr->tcol[0] = -1;
    WCHAR k[24], v[1400]; BxKey(cid, L"", k);
    if (GetPrivateProfileStringW(L"DcBox", k, L"", v, 1400, g_ini)) {
        WCHAR *f[16] = { 0 }; int n = 0;
        for (WCHAR *q = v; n < 15; ) { f[n++] = q; WCHAR *e = StrChrW(q, L'|'); if (!e) break; *e = 0; q = e + 1; }
        if (n >= 12) {
            lstrcpynW(fr->name, f[0], 40); fr->color = _wtoi(f[1]); fr->cols = _wtoi(f[2]); fr->rows = _wtoi(f[3]); fr->sort = _wtoi(f[4]); fr->showExt = _wtoi(f[5]); fr->view = _wtoi(f[6]);
            fr->click1 = _wtoi(f[7]); fr->collOn = _wtoi(f[8]); fr->isz = _wtoi(f[9]); fr->cur = _wtoi(f[10]); fr->ntab = _wtoi(f[11]);
            if (n >= 13) lstrcpynW(fr->pw, f[12], 65); if (n >= 14) lstrcpynW(fr->qq, f[13], 60); if (n >= 15) lstrcpynW(fr->qa, f[14], 65);
            if (fr->ntab < 1 || fr->ntab > BX_TABS) fr->ntab = 1; if (fr->isz < 24 || fr->isz > 112) fr->isz = 40; if (fr->cur < 0 || fr->cur >= fr->ntab) fr->cur = 0;
        }
    }
    WCHAR *buf = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 65536 * 2);
    if (buf) {
        for (int t = 0; t < fr->ntab; t++) {
            BxKey(cid, L"T", k); wsprintfW(k + lstrlenW(k), L"%d", t);
            if (!GetPrivateProfileStringW(L"DcBox", k, L"", buf, 65536, g_ini)) continue;
            WCHAR *q = buf; int fi = 0;
            while (q) {
                WCHAR *e = StrChrW(q, L'|'); if (e) *e = 0;
                if (fi == 0) lstrcpynW(fr->tname[t], q, 24); else if (fi == 1) fr->tcol[t] = _wtoi(q); else if (fi == 2) lstrcpynW(fr->tmap[t], q, MAX_PATH); else if (*q) BxAdd(fr, t, q, FALSE);
                fi++; q = e ? e + 1 : NULL;
            }
        }
        HeapFree(GetProcessHeap(), 0, buf);
    }
    return fr;
}
static void BxIconsTrim(DWORD age);
static void BxForget(DWORD cid, BOOL unhide) {
    for (int i = 0; i < BX_MAX; i++) if (g_bx[i].used && g_bx[i].cid == cid) {
        BoxSt *b = &g_bx[i];
        for (int t = 0; t < BX_TABS; t++) { if (unhide) for (int k = 0; k < b->n[t]; k++) BxHide(b->it[t][k], FALSE); BxFreeTab(b, t); }
        ZeroMemory(b, sizeof *b);
    }
    WCHAR k[24]; BxKey(cid, L"", k); WritePrivateProfileStringW(L"DcBox", k, NULL, g_ini);
    for (int t = 0; t < BX_TABS; t++) { BxKey(cid, L"T", k); wsprintfW(k + lstrlenW(k), L"%d", t); WritePrivateProfileStringW(L"DcBox", k, NULL, g_ini); }
    for (int i = 0; i < BX_MAX; i++) if (g_bx[i].used) return;
    BxIconsTrim(0);   /* last box removed: release the cached item icons */
}
/* the items of the current tab (a mapped folder is listed live) */
static void BxRefreshMap(BoxSt *b, int t) {
    if (!b->tmap[t][0]) return;
    DWORD now = GetTickCount(); if (b->mapTick && now - b->mapTick < 3000 && b->it[t]) return; b->mapTick = now | 1;
    BxFreeTab(b, t);
    b->it[t] = (WCHAR **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR *) * BX_ITEMS); if (!b->it[t]) return;
    WCHAR pat[MAX_PATH]; WIN32_FIND_DATAW fd; lstrcpynW(pat, b->tmap[t], MAX_PATH - 4); PathAppendW(pat, L"*");
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!lstrcmpW(fd.cFileName, L".") || !lstrcmpW(fd.cFileName, L"..") || (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) || b->n[t] >= BX_ITEMS) continue;
        WCHAR f[MAX_PATH]; lstrcpynW(f, b->tmap[t], MAX_PATH - 1); PathAppendW(f, fd.cFileName);
        WCHAR *c = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (lstrlenW(f) + 1) * 2); if (c) { lstrcpyW(c, f); b->it[t][b->n[t]++] = c; }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
/* icons: one small cache, oldest out */
static struct { WCHAR p[MAX_PATH]; GpBitmap *bm; DWORD t; } g_bxIc[96];
/* pictures the shell has no cached thumbnail for (a mapped folder nobody opened in Explorer): decode small ones ourselves */
static GpBitmap *BxFileThumb(const WCHAR *p, int px) {
    const WCHAR *x = PathFindExtensionW(p);
    if (!x || (lstrcmpiW(x, L".png") && lstrcmpiW(x, L".jpg") && lstrcmpiW(x, L".jpeg") && lstrcmpiW(x, L".bmp") && lstrcmpiW(x, L".gif") && lstrcmpiW(x, L".webp") && lstrcmpiW(x, L".tif") && lstrcmpiW(x, L".tiff"))) return NULL;
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(p, GetFileExInfoStandard, &fa) || fa.nFileSizeHigh || fa.nFileSizeLow > 6u * 1024 * 1024) return NULL;   /* big files would stall the UI */
    GpBitmap *src = NULL; if (GdipCreateBitmapFromFile(p, &src) != 0 || !src) return NULL;
    UINT w = 0, h = 0; GdipGetImageWidth(src, &w); GdipGetImageHeight(src, &h);
    GpBitmap *out = NULL;
    if (w && h) {
        GpGraphics *g = NULL; out = NewCache(px, &g);
        if (out && g) {
            float k = (float)px / (float)(w > h ? w : h), dw = w * k, dh = h * k;
            DrawImg(g, src, (px - dw) / 2, (px - dh) / 2, dw, dh, FALSE);
            GdipDeleteGraphics(g);
        }
    }
    GdipDisposeImage((GpImage *)src);
    return out;
}
static GpBitmap *BxShellImage(const WCHAR *p, int px) {   /* thumbnail (pictures, videos, documents) or the icon, with a proper alpha channel (no black rim) */
    IShellItemImageFactory *f = NULL; HBITMAP hb = NULL; GpBitmap *out = NULL;
    if (FAILED(SHCreateItemFromParsingName(p, NULL, &IID_IShellItemImageFactory, (void **)&f)) || !f) return NULL;
    SIZE sz = { px, px };
    /* a thumbnail only when the shell already has it cached (generating one can block the UI for seconds on a big video / PDF), else the icon */
    if (FAILED(f->lpVtbl->GetImage(f, sz, SIIGBF_THUMBNAILONLY | SIIGBF_INCACHEONLY | SIIGBF_BIGGERSIZEOK, &hb)) || !hb) {
        hb = NULL;
        { GpBitmap *th = BxFileThumb(p, px); if (th) { f->lpVtbl->Release(f); return th; } }
        if (FAILED(f->lpVtbl->GetImage(f, sz, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &hb)) || !hb) { f->lpVtbl->Release(f); return NULL; }
    }
    f->lpVtbl->Release(f);
    BITMAP bmi; if (GetObjectW(hb, sizeof bmi, &bmi) && bmi.bmWidth > 0 && bmi.bmHeight > 0) {
        int w = bmi.bmWidth, h = bmi.bmHeight; BITMAPINFO bi; ZeroMemory(&bi, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        BYTE *buf = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (size_t)w * h * 4);
        if (buf) {
            HDC dc = GetDC(NULL);
            if (GetDIBits(dc, hb, 0, h, buf, &bi, DIB_RGB_COLORS)) {
                BOOL pre = TRUE;   /* premultiplied or not: a colour channel above alpha means the shell gave straight alpha (read as premultiplied it looks speckled) */
                for (int k = 0; k < w * h && pre; k++) { BYTE *q = buf + (size_t)k * 4; if (q[0] > q[3] || q[1] > q[3] || q[2] > q[3]) pre = FALSE; }
                if (!pre) for (int k = 0; k < w * h; k++) { BYTE *q = buf + (size_t)k * 4; q[0] = (BYTE)((q[0] * q[3] + 127) / 255); q[1] = (BYTE)((q[1] * q[3] + 127) / 255); q[2] = (BYTE)((q[2] * q[3] + 127) / 255); }
                /* copy into memory GDI+ owns: a clone could keep pointing at buf, freed below (icons slowly turned to noise) */
                GdipCreateBitmapFromScan0(w, h, 0, PXF_PARGB, NULL, &out);
                if (out) {
                    GpRect rc = { 0, 0, w, h }; GpBitmapData bd;
                    if (GdipBitmapLockBits(out, &rc, 2 /* write */, PXF_PARGB, &bd) == 0) {
                        for (int y = 0; y < h; y++) memcpy((BYTE *)bd.Scan0 + (ptrdiff_t)y * bd.Stride, buf + (size_t)y * w * 4, (size_t)w * 4);
                        GdipBitmapUnlockBits(out, &bd);
                    } else { GdipDisposeImage((GpImage *)out); out = NULL; }
                }
            }
            ReleaseDC(NULL, dc); HeapFree(GetProcessHeap(), 0, buf);
        }
    }
    DeleteObject(hb);
    return out;
}
static GpBitmap *BxIcon(const WCHAR *p) {
    int old = 0;
    for (int i = 0; i < 96; i++) { if (g_bxIc[i].bm && !lstrcmpiW(g_bxIc[i].p, p)) { g_bxIc[i].t = GetTickCount(); return g_bxIc[i].bm; } if (g_bxIc[i].t < g_bxIc[old].t || !g_bxIc[i].bm) old = i; }
    GpBitmap *bm = BxShellImage(p, 96);
    if (!bm) {
        SHFILEINFOW sfi; ZeroMemory(&sfi, sizeof sfi);
        if (!SHGetFileInfoW(p, 0, &sfi, sizeof sfi, SHGFI_ICON | SHGFI_LARGEICON) || !sfi.hIcon) return NULL;
        GdipCreateBitmapFromHICON(sfi.hIcon, &bm); DestroyIcon(sfi.hIcon);
    }
    if (!bm) return NULL;
    if (g_bxIc[old].bm) GdipDisposeImage((GpImage *)g_bxIc[old].bm);
    lstrcpynW(g_bxIc[old].p, p, MAX_PATH); g_bxIc[old].bm = bm; g_bxIc[old].t = GetTickCount();
    return bm;
}
static void BxIconsTrim(DWORD age) { DWORD now = GetTickCount(); for (int i = 0; i < 96; i++) if (g_bxIc[i].bm && now - g_bxIc[i].t >= age) { GdipDisposeImage((GpImage *)g_bxIc[i].bm); ZeroMemory(&g_bxIc[i], sizeof g_bxIc[i]); } }
/* ordering */
static BoxSt *g_bxCmpB; static int g_bxCmpT;
static int BxCmp(const void *a, const void *c) {
    const WCHAR *p = g_bxCmpB->it[g_bxCmpT][*(const int *)a], *q = g_bxCmpB->it[g_bxCmpT][*(const int *)c];
    int sort = g_bxCmpB->sort;
    if (sort == 3) { WIN32_FILE_ATTRIBUTE_DATA x, y; ZeroMemory(&x, sizeof x); ZeroMemory(&y, sizeof y); GetFileAttributesExW(p, GetFileExInfoStandard, &x); GetFileAttributesExW(q, GetFileExInfoStandard, &y); return CompareFileTime(&y.ftLastWriteTime, &x.ftLastWriteTime); }
    if (sort == 2) { int r = lstrcmpiW(PathFindExtensionW(p), PathFindExtensionW(q)); if (r) return r; }
    return StrCmpLogicalW(PathFindFileNameW(p), PathFindFileNameW(q));
}
static void BxOrder(BoxSt *b, int t, int *ord) { int n = b->n[t]; for (int i = 0; i < n; i++) ord[i] = i; if (b->sort) { g_bxCmpB = b; g_bxCmpT = t; qsort(ord, n, sizeof(int), BxCmp); } }
static void BxDispName(const BoxSt *b, const WCHAR *p, WCHAR *o) {
    lstrcpynW(o, PathFindFileNameW(p), MAX_PATH);
    if (!b->showExt && !PathIsDirectoryW(p)) { const WCHAR *e = PathFindExtensionW(o); if (e && *e && lstrcmpiW(e, L".lnk") && lstrcmpiW(e, L".url")) *PathFindExtensionW(o) = 0; else if (e && (!lstrcmpiW(e, L".lnk") || !lstrcmpiW(e, L".url"))) *PathFindExtensionW(o) = 0; }
}
/* ---- drawing ---- */
static void BxLock(GpGraphics *g, float cx, float cy, float s, ARGB c) {
    StrokeRR(g, c, s * 0.08f, cx - s * 0.32f, cy - s * 0.02f, s * 0.64f, s * 0.48f, s * 0.08f);
    GpPen *p = NULL; GdipCreatePen1(c, s * 0.08f, 2, &p); if (p) { GdipDrawArc(g, p, cx - s * 0.2f, cy - s * 0.46f, s * 0.4f, s * 0.9f, 180, 180); GdipDeletePen(p); }
    FillRR(g, c, cx - s * 0.05f, cy + s * 0.12f, s * 0.1f, s * 0.16f, s * 0.04f);
}
static void BxPaint(GpGraphics *g, GpBitmap *bm, float x, float y, float sz) { UINT iw = 32, ih = 32; if (!bm) return; GdipGetImageWidth((GpImage *)bm, &iw); GdipGetImageHeight((GpImage *)bm, &ih); GdipDrawImageRectRect(g, (GpImage *)bm, x, y, sz, sz, 0, 0, (float)iw, (float)ih, 2, NULL, NULL, NULL); }
static void BxEnsureDrop(DcSlot *s);
static void DcDrawBox(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    if (!s->cid[ci]) s->cid[ci] = DcNewCid();
    BoxSt *b = BxGet(s->cid[ci]); if (!b) return;
    BxEnsureDrop(s);
    ARGB acc = b->color >= 0 ? ARGBC(255, (b->color >> 16) & 255, (b->color >> 8) & 255, b->color & 255) : L->acc;
    float pad = (float)Sc(10), hh = (float)Sc(30);
    if (b->color >= 0) DcRR(g, ARGBC(L->dark ? 84 : 64, (b->color >> 16) & 255, (b->color >> 8) & 255, b->color & 255), x, y, w, h, 0.f);   /* v2.9.6: the box colour tints the whole card */
    if (b->pw[0] && !b->unlocked) {
        BxLock(g, x + w / 2, y + h * 0.42f, (float)Sc(34), DcK(L->ink));
        DcTx(g, b->name, Sc(13), 1, x, y + h * 0.62f, w, (float)Sc(18), L->ink, 1);
        DcTx(g, L"已加密 · 点击解锁", Sc(11), 0, x, y + h * 0.62f + Sc(18), w, (float)Sc(16), L->sub, 1);
        DcHitAdd(s, x, y, w, h, DA_BL, 0, ci); return;
    }
    BxRefreshMap(b, b->cur);
    int n = b->n[b->cur]; WCHAR t[96];
    wsprintfW(t, L"%s", b->name);
    DcTx(g, t, Sc(14), 1, x + pad, y + Sc(4), w - pad * 2 - Sc(60), hh - Sc(4), L->ink, 0);
    wsprintfW(t, L"%d 项%s", n, b->pw[0] ? L" · 已加密" : L"");
    DcTx(g, t, Sc(11), 0, x + w - pad - Sc(70), y + Sc(4), (float)Sc(70), hh - Sc(4), L->sub, 2);
    DcHitAdd(s, x, y, w, hh, DA_BH, 0, ci);
    if (b->collapsed) return;
    float ty = y + hh, tabh = (float)Sc(24);
    {   /* tabs */
        float tx = x + pad;
        for (int k = 0; k < b->ntab && tx < x + w - Sc(30); k++) {
            float tw = TextWidth(g, b->tname[k], g_font) + Sc(18); ARGB tc = b->tcol[k] >= 0 ? ARGBC(255, (b->tcol[k] >> 16) & 255, (b->tcol[k] >> 8) & 255, b->tcol[k] & 255) : acc;
            if (k == b->cur) DcRR(g, tc, tx, ty + 2, tw, tabh - 4, (tabh - 4) / 2);
            else DcRR(g, L->dark ? ARGBC(30, 255, 255, 255) : ARGBC(20, 0, 0, 0), tx, ty + 2, tw, tabh - 4, (tabh - 4) / 2);
            DcTx(g, b->tname[k], Sc(11), k == b->cur, tx, ty + 2, tw, tabh - 4, k == b->cur ? ARGBC(255, 255, 255, 255) : L->sub, 1);
            DcHitAdd(s, tx, ty, tw, tabh, DA_BT, k, ci); tx += tw + Sc(4);
        }
        if (b->ntab < BX_TABS) { DcTx(g, L"+", Sc(14), 1, tx, ty + 2, (float)Sc(22), tabh - 4, L->sub, 1); DcHitAdd(s, tx, ty, (float)Sc(22), tabh, DA_BP, 0, ci); }
    }
    float ay = ty + tabh + Sc(2), ah = y + h - ay - Sc(6);
    if (n == 0) { DcTx(g, b->tmap[b->cur][0] ? L"这个文件夹是空的" : L"把文件拖进来，或右键 → 添加", Sc(12), 0, x, ay, w, ah, L->sub, 1); return; }
    int *ord = (int *)HeapAlloc(GetProcessHeap(), 0, sizeof(int) * n); if (!ord) return;
    BxOrder(b, b->cur, ord);
    float cw, ch; int cols;
    if (b->view == 1) { cols = 1; cw = w - pad * 2; ch = (float)Sc(26); }
    else { cols = b->cols > 0 ? b->cols : (int)((w - pad * 2) / (b->isz * (g_dpi / 96.f) + Sc(26))); if (cols < 1) cols = 1; cw = (w - pad * 2) / cols; ch = b->isz * (g_dpi / 96.f) + Sc(30); if (b->rows > 0) ch = ah / b->rows; }
    int rowsVis = (int)(ah / ch); if (rowsVis < 1) rowsVis = 1;
    int totalRows = (n + cols - 1) / cols, maxScroll = totalRows > rowsVis ? totalRows - rowsVis : 0;
    if (b->scroll > maxScroll) b->scroll = maxScroll; if (b->scroll < 0) b->scroll = 0;
    for (int k = b->scroll * cols; k < n && k < (b->scroll + rowsVis) * cols; k++) {
        int idx = ord[k], r = k / cols - b->scroll, c = k % cols; const WCHAR *p = b->it[b->cur][idx];
        float cx = x + pad + c * cw, cy = ay + r * ch; GpBitmap *bm = BxIcon(p); WCHAR nm[MAX_PATH];
        BxDispName(b, p, nm);
        if (b->view == 1) {
            float is = (float)Sc(20); BxPaint(g, bm, cx + 2, cy + (ch - is) / 2, is);
            DcTx(g, nm, Sc(12), 0, cx + is + Sc(8), cy, cw - is - Sc(10), ch, L->ink, 0);
        } else {
            float is = b->isz * (g_dpi / 96.f); if (is > cw - 6) is = cw - 6;
            BxPaint(g, bm, cx + (cw - is) / 2, cy + 2, is);
            WCHAR fit[MAX_PATH]; DcFit(g, nm, DcFont(Sc(11), 0), cw - Sc(4), fit, MAX_PATH);
            DcTx(g, fit, Sc(11), 0, cx, cy + is + 3, cw, ch - is - 4, L->ink, 1);
        }
        DcHitAdd(s, cx, cy, cw, ch, DA_BI, idx, ci);
    }
    HeapFree(GetProcessHeap(), 0, ord);
}

/* ---- helpers: open, clipboard, delete, compress ---- */
static void BxOpenPath(const WCHAR *p) { ShellExecuteW(NULL, L"open", p, NULL, PathIsDirectoryW(p) ? NULL : NULL, SW_SHOWNORMAL); }
static void BxReveal(const WCHAR *p) { WCHAR a[MAX_PATH + 16]; wsprintfW(a, L"/select,\"%s\"", p); ShellExecuteW(NULL, L"open", L"explorer.exe", a, NULL, SW_SHOWNORMAL); }
static void BxClipFiles(const WCHAR *p, BOOL cut) {
    size_t len = sizeof(DROPFILES) + (lstrlenW(p) + 2) * 2; HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, len); if (!hg) return;
    DROPFILES *df = (DROPFILES *)GlobalLock(hg); df->pFiles = sizeof(DROPFILES); df->fWide = TRUE; lstrcpyW((WCHAR *)((BYTE *)df + sizeof *df), p); GlobalUnlock(hg);
    HGLOBAL he = GlobalAlloc(GMEM_MOVEABLE, 4); if (he) { DWORD *e = (DWORD *)GlobalLock(he); *e = cut ? 2 : 5; GlobalUnlock(he); }
    if (OpenClipboard(NULL)) { EmptyClipboard(); SetClipboardData(CF_HDROP, hg); if (he) SetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect"), he); CloseClipboard(); } else { GlobalFree(hg); if (he) GlobalFree(he); }
}
static void BxClipText(const WCHAR *t) { size_t len = (lstrlenW(t) + 1) * 2; HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, len); if (!hg) return; memcpy(GlobalLock(hg), t, len); GlobalUnlock(hg); if (OpenClipboard(NULL)) { EmptyClipboard(); SetClipboardData(CF_UNICODETEXT, hg); CloseClipboard(); } else GlobalFree(hg); }
static int BxAddHdrop(BoxSt *b, int t, HDROP hd) {
    int n = 0, c = DragQueryFileW(hd, 0xFFFFFFFF, NULL, 0);
    for (int i = 0; i < c; i++) { WCHAR f[MAX_PATH]; if (DragQueryFileW(hd, i, f, MAX_PATH) && BxAdd(b, t, f, TRUE)) n++; }
    if (n) BxSave(b);
    return n;
}
static BOOL BxIsArchive(const WCHAR *p) { const WCHAR *e = PathFindExtensionW(p); static const WCHAR *x[] = { L".zip", L".7z", L".rar", L".tar", L".gz", L".tgz", L".bz2", L".xz", L".iso" }; for (int i = 0; i < 9; i++) if (!lstrcmpiW(e, x[i])) return TRUE; return FALSE; }
static void BxRun(const WCHAR *args) { ShellExecuteW(NULL, L"open", L"cmd.exe", args, NULL, SW_HIDE); }
/* ---- drop target (files dragged into the box) ---- */
typedef struct { const IDropTargetVtbl *v; DcSlot *s; } BxDT;
static BxDT g_bxDT[DC_SLOTS]; static HWND g_bxDrHw[DC_SLOTS];
static BOOL BxHasHdrop(IDataObject *o) { FORMATETC f = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; return o && o->lpVtbl->QueryGetData(o, &f) == S_OK; }
static HRESULT STDMETHODCALLTYPE Dt_QI(IDropTarget *t, REFIID r, void **o) { if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IDropTarget)) { *o = t; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE Dt_AR(IDropTarget *t) { (void)t; return 1; }
static HRESULT STDMETHODCALLTYPE Dt_Enter(IDropTarget *t, IDataObject *o, DWORD k, POINTL p, DWORD *e) { (void)t; (void)k; (void)p; *e = BxHasHdrop(o) ? DROPEFFECT_LINK : DROPEFFECT_NONE; return S_OK; }
static HRESULT STDMETHODCALLTYPE Dt_Over(IDropTarget *t, DWORD k, POINTL p, DWORD *e) { (void)t; (void)k; (void)p; *e = DROPEFFECT_LINK; return S_OK; }
static HRESULT STDMETHODCALLTYPE Dt_Leave(IDropTarget *t) { (void)t; return S_OK; }
static HRESULT STDMETHODCALLTYPE Dt_Drop(IDropTarget *t, IDataObject *o, DWORD k, POINTL p, DWORD *e) {
    (void)k; (void)p; DcSlot *s = ((BxDT *)t)->s; *e = DROPEFFECT_NONE;
    FORMATETC f = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM sm; ZeroMemory(&sm, sizeof sm);
    int ci = -1; for (int i = 0; i < s->n; i++) if (s->kind[i] == DK_BOX) { ci = i; break; }
    if (ci < 0 || !o || o->lpVtbl->GetData(o, &f, &sm) != S_OK) return S_OK;
    BoxSt *b = BxGet(s->cid[ci]);
    if (b && !(b->pw[0] && !b->unlocked) && !b->tmap[b->cur][0]) { if (BxAddHdrop(b, b->cur, (HDROP)sm.hGlobal)) { *e = DROPEFFECT_LINK; DcRender(s, TRUE); } }
    ReleaseStgMedium(&sm);
    return S_OK;
}
static const IDropTargetVtbl g_bxDTV = { Dt_QI, Dt_AR, Dt_AR, Dt_Enter, Dt_Over, Dt_Leave, Dt_Drop };
static void BxEnsureDrop(DcSlot *s) {
    int i = (int)(s - g_dcs); if (i < 0 || i >= DC_SLOTS || !s->hw || g_bxDrHw[i] == s->hw) return;
    g_bxDT[i].v = &g_bxDTV; g_bxDT[i].s = s;
    if (RegisterDragDrop(s->hw, (IDropTarget *)&g_bxDT[i]) == S_OK) g_bxDrHw[i] = s->hw;
}
/* ---- drag source (files dragged out of the box) ---- */
typedef struct { const IDropSourceVtbl *v; } BxDS;
static HRESULT STDMETHODCALLTYPE Ds_QI(IDropSource *t, REFIID r, void **o) { if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IDropSource)) { *o = t; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE Ds_AR(IDropSource *t) { (void)t; return 1; }
static HRESULT STDMETHODCALLTYPE Ds_QCD(IDropSource *t, BOOL esc, DWORD k) { (void)t; if (esc) return DRAGDROP_S_CANCEL; if (!(k & MK_LBUTTON)) return DRAGDROP_S_DROP; return S_OK; }
static HRESULT STDMETHODCALLTYPE Ds_GF(IDropSource *t, DWORD e) { (void)t; (void)e; return DRAGDROP_S_USEDEFAULTCURSORS; }
static const IDropSourceVtbl g_bxDSV = { Ds_QI, Ds_AR, Ds_AR, Ds_QCD, Ds_GF };
static void BxDragOut(DcSlot *s, int ci, int idx) {
    BoxSt *b = BxGet(s->cid[ci]); if (!b || idx < 0 || idx >= b->n[b->cur]) return;
    WCHAR path[MAX_PATH]; lstrcpynW(path, b->it[b->cur][idx], MAX_PATH);
    PIDLIST_ABSOLUTE pidl = NULL; if (FAILED(SHParseDisplayName(path, NULL, &pidl, 0, NULL)) || !pidl) return;
    IDataObject *dobj = NULL;
    if (SUCCEEDED(SHCreateDataObject(NULL, 1, (PCUITEMID_CHILD_ARRAY)&pidl, NULL, &IID_IDataObject, (void **)&dobj)) && dobj) {
        BxDS ds = { &g_bxDSV }; DWORD eff = 0;
        BOOL mapped = b->tmap[b->cur][0] != 0;
        if (!mapped) BxHide(path, FALSE);   /* a hidden file would stay hidden wherever it is dropped */
        g_dcBusy++;
        DoDragDrop(dobj, (IDropSource *)&ds, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &eff);
        g_dcBusy--;
        dobj->lpVtbl->Release(dobj);
        if (!mapped) {
            if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) { for (int i = 0; i < b->n[b->cur]; i++) if (!lstrcmpiW(b->it[b->cur][i], path)) { BxDel(b, b->cur, i, FALSE); break; } BxSave(b); }
            else BxHide(path, TRUE);
        }
    }
    CoTaskMemFree(pidl);
    DcRender(s, TRUE);
}
/* ---- lock ---- */
static BOOL BxAsk(const WCHAR *title, const WCHAR *q, WCHAR *out, int cch) { out[0] = 0; return InputBox(g_hwnd, title, q, out, cch, NULL, NULL, 0) && out[0]; }
static BOOL BxUnlock(BoxSt *b) {
    WCHAR in[60], h[65];
    if (!BxAsk(b->name, L"请输入盒子密码：", in, 60)) return FALSE;
    BxHash(b->cid, in, h);
    if (!lstrcmpW(h, b->pw)) { b->unlocked = TRUE; return TRUE; }
    if (b->qq[0] && MessageBoxW(NULL, L"密码不对。要通过密保问题找回吗？", b->name, MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) == IDYES) {
        WCHAR a[60], ah[65]; if (!BxAsk(b->name, b->qq, a, 60)) return FALSE;
        CharLowerW(a); BxHash(b->cid, a, ah);
        if (lstrcmpW(ah, b->qa)) { MessageBoxW(NULL, L"答案不对。", b->name, MB_OK | MB_ICONWARNING | MB_TOPMOST); return FALSE; }
        if (MessageBoxW(NULL, L"答案正确。\n选“是”：重新设置密码；选“否”：直接删除密码。", b->name, MB_YESNO | MB_TOPMOST) == IDYES) {
            WCHAR np[60]; if (BxAsk(b->name, L"新密码：", np, 60)) { BxHash(b->cid, np, b->pw); b->unlocked = TRUE; BxSave(b); return TRUE; }
            return FALSE;
        }
        b->pw[0] = 0; b->qq[0] = 0; b->qa[0] = 0; b->unlocked = TRUE; BxSave(b); return TRUE;
    }
    MessageBoxW(NULL, L"密码不对。", b->name, MB_OK | MB_ICONWARNING | MB_TOPMOST);
    return FALSE;
}
static void BxSetPw(BoxSt *b) {
    WCHAR p1[60], p2[60];
    if (b->pw[0] && !BxUnlock(b)) return;   /* changing or removing the password always asks for it again */
    if (!BxAsk(b->name, L"设置新密码：", p1, 60)) return;
    if (!BxAsk(b->name, L"再输入一次：", p2, 60) || lstrcmpW(p1, p2)) { MessageBoxW(NULL, L"两次输入不一致。", b->name, MB_OK | MB_TOPMOST); return; }
    BxHash(b->cid, p1, b->pw);
    WCHAR q[60], a[60];
    if (BxAsk(b->name, L"设置一个密保问题（可留空取消），例如：我的第一只宠物叫什么？", q, 60) && BxAsk(b->name, L"这个问题的答案：", a, 60)) { lstrcpynW(b->qq, q, 60); CharLowerW(a); BxHash(b->cid, a, b->qa); }
    else { b->qq[0] = 0; b->qa[0] = 0; }
    b->unlocked = TRUE; BxSave(b);
}
static void BxTick(void) {   /* a click outside an unlocked, protected box locks it again */
    if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) return;
    POINT c; GetCursorPos(&c);
    for (int i = 0; i < DC_SLOTS; i++) {
        DcSlot *s = &g_dcs[i]; if (!s->used || !s->hw) continue;
        for (int k = 0; k < s->n; k++) if (s->kind[k] == DK_BOX) {
            BoxSt *b = BxGet(s->cid[k]); RECT r;
            if (b && b->pw[0] && b->unlocked && GetWindowRect(s->hw, &r) && !PtInRect(&r, c)) { b->unlocked = FALSE; DcRender(s, TRUE); }
        }
    }
}
/* ---- clicks ---- */
static void BxItemClick(DcSlot *s, int ci, int idx) {
    BoxSt *b = BxGet(s->cid[ci]); if (!b || idx < 0 || idx >= b->n[b->cur]) return;
    DWORD now = GetTickCount();
    if (b->click1 || (b->lastItem == idx && now - b->lastTick < 600)) { b->lastItem = -1; BxOpenPath(b->it[b->cur][idx]); }
    else { b->lastItem = idx; b->lastTick = now; }
}
static void BxAction(DcSlot *s, int act, int arg, int ci) {   /* DA_BI / DA_BT / DA_BH / DA_BL / DA_BP */
    BoxSt *b = BxGet(s->cid[ci]); if (!b) return;
    if (act == DA_BI) BxItemClick(s, ci, arg);
    else if (act == DA_BT) { b->cur = arg; b->scroll = 0; b->mapTick = 0; BxSave(b); }
    else if (act == DA_BH) {
        if (!b->collOn) return;
        if (!b->collapsed) { b->prevSize = s->size; b->collapsed = 1; s->size = DS_T; s->csz[ci] = DS_T; }
        else { b->collapsed = 0; int z = b->prevSize ? b->prevSize : DS_M; s->size = z; s->csz[ci] = (BYTE)z; }
        DcSlotLayout(s, TRUE);
    }
    else if (act == DA_BL) { if (BxUnlock(b)) DcRender(s, TRUE); }
    else if (act == DA_BP && b->ntab < BX_TABS) {
        WCHAR nm[24]; if (!InputBox(g_hwnd, L"新建标签页", L"标签页名称：", nm, 24, NULL, NULL, 0) || !nm[0]) return;
        lstrcpynW(b->tname[b->ntab], nm, 24); b->tcol[b->ntab] = -1; b->cur = b->ntab++; BxSave(b);
    }
}
/* ---- menus ---- */
static void BxNativeMenu(HWND owner, const WCHAR *path) {   /* the real Windows shell context menu of the file (the same one Explorer shows) */
    PIDLIST_ABSOLUTE pidl = NULL; IShellFolder *sf = NULL; PCUITEMID_CHILD child = NULL;
    if (FAILED(SHParseDisplayName(path, NULL, &pidl, 0, NULL)) || !pidl) return;
    if (SUCCEEDED(SHBindToParent(pidl, &IID_IShellFolder, (void **)&sf, &child)) && sf) {
        IContextMenu *cm = NULL;
        if (SUCCEEDED(sf->lpVtbl->GetUIObjectOf(sf, owner, 1, &child, &IID_IContextMenu, NULL, (void **)&cm)) && cm) {
            HMENU hm = CreatePopupMenu(); POINT p; GetCursorPos(&p);
            if (hm && SUCCEEDED(cm->lpVtbl->QueryContextMenu(cm, hm, 0, 1, 0x7FFF, CMF_NORMAL | CMF_CANRENAME))) {
                SetForegroundWindow(owner);
                int id = TrackPopupMenu(hm, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, owner, NULL);
                if (id > 0) { CMINVOKECOMMANDINFO ci; ZeroMemory(&ci, sizeof ci); ci.cbSize = sizeof ci; ci.hwnd = owner; ci.lpVerb = MAKEINTRESOURCEA(id - 1); ci.nShow = SW_SHOWNORMAL; cm->lpVtbl->InvokeCommand(cm, &ci); }
            }
            if (hm) DestroyMenu(hm);
            cm->lpVtbl->Release(cm);
        }
        sf->lpVtbl->Release(sf);
    }
    CoTaskMemFree(pidl);
}
static BOOL BxItemMenu(DcSlot *s, int ci) {   /* right-click on an icon: its own menu. FALSE = the click was not on an icon */
    BoxSt *b = BxGet(s->cid[ci]); if (!b || (b->pw[0] && !b->unlocked)) return FALSE;
    POINT c; GetCursorPos(&c); ScreenToClient(s->hw, &c);
    int hi = DcHitAt(s, c.x, c.y); if (hi < 0 || s->h[hi].act != DA_BI) return FALSE;
    int idx = s->h[hi].arg, t = b->cur; if (idx < 0 || idx >= b->n[t]) return FALSE;
    WCHAR path[MAX_PATH]; lstrcpynW(path, b->it[t][idx], MAX_PATH);
    if (cfg.dcWinMenu) { gMenuOpen = TRUE; ClosePreview(); g_dcBusy++; BxNativeMenu(s->hw, path); g_dcBusy--; gMenuOpen = FALSE; gLastNear = GetTickCount(); b->mapTick = 0; return TRUE; }
    CmItem m[16]; int n = 0; BOOL mapped = b->tmap[t][0] != 0;
    n = CmAdd(m, n, 8200, L"打开", 0); n = CmAdd(m, n, 8201, L"在文件资源管理器中打开（显示位置）", 0); n = CmAdd(m, n, 8202, L"复制路径", 0); n = CmAdd(m, n, 0, L"", CM_SEP);
    n = CmAdd(m, n, 8203, L"复制", 0); n = CmAdd(m, n, 8204, L"剪切", 0); if (!mapped) n = CmAdd(m, n, 8205, L"粘贴（加入盒子）", 0);
    n = CmAdd(m, n, 8206, L"重命名…", 0); n = CmAdd(m, n, 0, L"", CM_SEP);
    n = CmAdd(m, n, 8207, L"压缩为 zip", 0); if (BxIsArchive(path)) n = CmAdd(m, n, 8208, L"解压缩到同名文件夹", 0);
    n = CmAdd(m, n, 0, L"", CM_SEP);
    n = CmAdd(m, n, 8209, L"删除（删除原始文件）", CM_RED); if (!mapped) { n = CmAdd(m, n, 8210, L"移出盒子（不再显示在盒子里）", 0); n = CmAdd(m, n, 8211, L"解散盒子", CM_RED); }
    POINT p; GetCursorPos(&p); HWND me = s->hw;
    gMenuOpen = TRUE; ClosePreview(); g_dcBusy++;
    int r = ShowMenu(m, n, p.x, p.y);
    g_dcBusy--; gMenuOpen = FALSE; gLastNear = GetTickCount();
    if (!r || !s->used || s->hw != me) return TRUE;
    WCHAR dir[MAX_PATH], a[MAX_PATH * 3]; lstrcpynW(dir, path, MAX_PATH); PathRemoveFileSpecW(dir);
    if (r == 8200) BxOpenPath(path);
    else if (r == 8201) BxReveal(path);
    else if (r == 8202) BxClipText(path);
    else if (r == 8203) BxClipFiles(path, FALSE);
    else if (r == 8204) BxClipFiles(path, TRUE);
    else if (r == 8205) { if (OpenClipboard(NULL)) { HANDLE h = GetClipboardData(CF_HDROP); if (h) BxAddHdrop(b, t, (HDROP)h); CloseClipboard(); } }
    else if (r == 8206) {
        WCHAR nn[MAX_PATH]; lstrcpynW(nn, PathFindFileNameW(path), MAX_PATH);
        if (InputBox(g_hwnd, L"重命名", L"新名称：", nn, MAX_PATH, NULL, NULL, 0) && nn[0]) {
            WCHAR np[MAX_PATH]; lstrcpynW(np, dir, MAX_PATH); PathAppendW(np, nn);
            BOOL hid = !mapped && BxOnDesktop(path); if (hid) BxHide(path, FALSE);
            if (MoveFileW(path, np)) { if (!mapped) { WCHAR *c2 = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (lstrlenW(np) + 1) * 2); if (c2) { lstrcpyW(c2, np); HeapFree(GetProcessHeap(), 0, b->it[t][idx]); b->it[t][idx] = c2; } if (hid) BxHide(np, TRUE); BxSave(b); } b->mapTick = 0; }
            else { if (hid) BxHide(path, TRUE); MessageBoxW(NULL, L"重命名失败（文件可能正在使用）。", b->name, MB_OK | MB_TOPMOST); }
        }
    }
    else if (r == 8207) { wsprintfW(a, L"/c tar.exe -a -c -f \"%s.zip\" -C \"%s\" \"%s\"", path, dir, PathFindFileNameW(path)); BxHide(path, FALSE); BxRun(a); if (!mapped) { WCHAR z[MAX_PATH]; wsprintfW(z, L"%s.zip", path); Sleep(0); BxAdd(b, t, z, FALSE); BxHide(path, TRUE); BxSave(b); } }
    else if (r == 8208) { WCHAR od[MAX_PATH]; lstrcpynW(od, path, MAX_PATH); PathRemoveExtensionW(od); CreateDirectoryW(od, NULL); wsprintfW(a, L"/c tar.exe -xf \"%s\" -C \"%s\"", path, od); BxRun(a); if (!mapped) { BxAdd(b, t, od, TRUE); BxSave(b); } }
    else if (r == 8209) {
        WCHAR from[MAX_PATH + 2] = { 0 }; lstrcpynW(from, path, MAX_PATH); SHFILEOPSTRUCTW fo; ZeroMemory(&fo, sizeof fo);
        fo.wFunc = FO_DELETE; fo.pFrom = from; fo.fFlags = FOF_ALLOWUNDO;
        BxHide(path, FALSE);
        if (SHFileOperationW(&fo) == 0 && !fo.fAnyOperationsAborted) { if (!mapped) { BxDel(b, t, idx, FALSE); BxSave(b); } b->mapTick = 0; }
        else BxHide(path, TRUE);
    }
    else if (r == 8210) { BxDel(b, t, idx, TRUE); BxSave(b); }
    else if (r == 8211) { DWORD cid = b->cid; BxForget(cid, TRUE); DcSlotKill(s); }
    if (s->used && s->hw == me) DcRender(s, TRUE);
    DcSaveSlots();
    return TRUE;
}
static void BxMenuAdd(CmItem *m, int *pn, DcSlot *s, int ci) {   /* the box's own entries inside the card menu */
    static CmItem add[6], tab[16], col[12], set[16], cl[10], rw[8], so[5], vw[3], isz[5], tc[12], clk[3];
    BoxSt *b = BxGet(s->cid[ci]); if (!b) return; int n = *pn, na = 0, nt = 0, ns = 0, nc = 0, nr = 0, nso = 0, nv = 0, ni = 0, ntc = 0, nk = 0, ncl = 0;
    na = CmAdd(add, na, 8001, L"添加文件…", 0); na = CmAdd(add, na, 8002, L"添加文件夹…", 0); na = CmAdd(add, na, 8003, L"映射一个文件夹到当前标签页…", 0); na = CmAdd(add, na, 8004, L"粘贴", 0);
    n = CmAddSub(m, n, L"添加到盒子", add, na);
    nt = CmAdd(tab, nt, 8010, L"新建标签页…", 0); nt = CmAdd(tab, nt, 8011, L"重命名当前标签页…", 0); if (b->ntab > 1) nt = CmAdd(tab, nt, 8012, L"删除当前标签页", CM_RED);
    for (int k = 0; k < 10; k++) ntc = CmAdd(tc, ntc, 8013 + k, g_bxColN[k], b->tcol[b->cur] == g_bxCol[k] ? CM_CHECK : 0);
    nt = CmAddSub(tab, nt, L"当前标签页颜色", tc, ntc);
    n = CmAddSub(m, n, L"标签页", tab, nt);
    for (int k = 0; k < 10; k++) nc = CmAdd(col, nc, 8030 + k, g_bxColN[k], b->color == g_bxCol[k] ? CM_CHECK : 0);
    ns = CmAdd(set, ns, 8040, L"重命名盒子…", 0); ns = CmAddSub(set, ns, L"盒子颜色", col, nc);
    for (int k = 0; k < 9; k++) { WCHAR t[16]; if (k) wsprintfW(t, L"%d 列", k); else lstrcpyW(t, L"自动"); ncl = CmAdd(cl, ncl, 8050 + k, t, b->cols == k ? CM_CHECK : 0); }
    ns = CmAddSub(set, ns, L"列数", cl, ncl);
    for (int k = 0; k < 7; k++) { WCHAR t[16]; if (k) wsprintfW(t, L"%d 行", k); else lstrcpyW(t, L"自动"); nr = CmAdd(rw, nr, 8060 + k, t, b->rows == k ? CM_CHECK : 0); }
    ns = CmAddSub(set, ns, L"行数", rw, nr);
    { static const WCHAR *sn[4] = { L"手动（加入顺序）", L"名称", L"类型", L"修改时间（新→旧）" }; for (int k = 0; k < 4; k++) nso = CmAdd(so, nso, 8070 + k, sn[k], b->sort == k ? CM_CHECK : 0); }
    ns = CmAddSub(set, ns, L"排列顺序", so, nso);
    nv = CmAdd(vw, nv, 8075, L"网格", b->view == 0 ? CM_CHECK : 0); nv = CmAdd(vw, nv, 8076, L"列表", b->view == 1 ? CM_CHECK : 0);
    ns = CmAddSub(set, ns, L"视图", vw, nv);
    { static const int sz[4] = { 32, 40, 56, 72 }; static const WCHAR *zn[4] = { L"小", L"中", L"大", L"特大" }; for (int k = 0; k < 4; k++) ni = CmAdd(isz, ni, 8090 + k, zn[k], b->isz == sz[k] ? CM_CHECK : 0); }
    ns = CmAddSub(set, ns, L"图标大小（Ctrl + 滚轮也可调）", isz, ni);
    ns = CmAdd(set, ns, 8080, L"显示扩展名", b->showExt ? CM_CHECK : 0);
    nk = CmAdd(clk, nk, 8081, L"单击打开", b->click1 ? CM_CHECK : 0); nk = CmAdd(clk, nk, 8082, L"双击打开", !b->click1 ? CM_CHECK : 0);
    ns = CmAddSub(set, ns, L"打开方式", clk, nk);
    ns = CmAdd(set, ns, 8083, L"点击标题行折叠 / 展开", b->collOn ? CM_CHECK : 0);
    n = CmAddSub(m, n, L"盒子设置", set, ns);
    n = CmAdd(m, n, 8100, L"自动整理桌面图标到盒子…", 0);
    n = CmAdd(m, n, 8101, b->pw[0] ? L"修改密码 / 密保问题…" : L"加密这个盒子…", 0); if (b->pw[0]) n = CmAdd(m, n, 8102, L"取消密码", 0);
    n = CmAdd(m, n, 8110, L"再添加一个盒子", CM_BLUE); n = CmAdd(m, n, 8120, L"解散盒子（图标回到桌面）", CM_RED);
    n = CmAdd(m, n, 0, L"", CM_SEP);
    *pn = n;
}
static void BxAutoOrganize(void);
static void BxCmd(DcSlot *s, int ci, int r) {
    BoxSt *b = BxGet(s->cid[ci]); if (!b) return; int t = b->cur;
    if (b->pw[0] && !BxUnlock(b)) return;   /* changing or removing the password always asks for it again */
    if (r == 8001) {
        static WCHAR buf[8192]; OPENFILENAMEW o; ZeroMemory(&o, sizeof o); buf[0] = 0; o.lStructSize = sizeof o; o.lpstrFile = buf; o.nMaxFile = 8192; o.lpstrFilter = L"所有文件\0*.*\0";
        o.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_NODEREFERENCELINKS;
        if (GetOpenFileNameW(&o)) { const WCHAR *d = buf, *f = buf + lstrlenW(buf) + 1; if (!*f) BxAdd(b, t, d, TRUE); else for (; *f; f += lstrlenW(f) + 1) { WCHAR full[MAX_PATH]; lstrcpynW(full, d, MAX_PATH - 1); PathAppendW(full, f); BxAdd(b, t, full, TRUE); } BxSave(b); }
    } else if (r == 8002 || r == 8003) {
        BROWSEINFOW bi; WCHAR d[MAX_PATH]; ZeroMemory(&bi, sizeof bi); bi.pszDisplayName = d; bi.lpszTitle = r == 8002 ? L"选择要加入盒子的文件夹" : L"选择要映射的文件夹（盒子里实时显示它的内容）"; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        LPITEMIDLIST pid = SHBrowseForFolderW(&bi);
        if (pid) {
            if (SHGetPathFromIDListW(pid, d)) { if (r == 8002) BxAdd(b, t, d, TRUE); else { if (b->n[t]) { BxFreeTab(b, t); } lstrcpynW(b->tmap[t], d, MAX_PATH); b->mapTick = 0; } BxSave(b); }
            CoTaskMemFree(pid);
        }
    } else if (r == 8004) { if (OpenClipboard(NULL)) { HANDLE h = GetClipboardData(CF_HDROP); if (h) BxAddHdrop(b, t, (HDROP)h); CloseClipboard(); } }
    else if (r == 8010) BxAction(s, DA_BP, 0, ci);
    else if (r == 8011) { WCHAR nm[24]; lstrcpynW(nm, b->tname[t], 24); if (InputBox(g_hwnd, L"重命名标签页", L"标签页名称：", nm, 24, NULL, NULL, 0) && nm[0]) { lstrcpynW(b->tname[t], nm, 24); BxSave(b); } }
    else if (r == 8012 && b->ntab > 1) {
        for (int k = 0; k < b->n[t]; k++) BxHide(b->it[t][k], FALSE);
        BxFreeTab(b, t);
        for (int k = t; k + 1 < b->ntab; k++) { lstrcpyW(b->tname[k], b->tname[k + 1]); b->tcol[k] = b->tcol[k + 1]; lstrcpyW(b->tmap[k], b->tmap[k + 1]); b->it[k] = b->it[k + 1]; b->n[k] = b->n[k + 1]; }
        b->it[b->ntab - 1] = NULL; b->n[b->ntab - 1] = 0; b->tmap[b->ntab - 1][0] = 0; b->ntab--; if (b->cur >= b->ntab) b->cur = b->ntab - 1; BxSave(b);
    }
    else if (r >= 8013 && r < 8023) { b->tcol[t] = g_bxCol[r - 8013]; BxSave(b); }
    else if (r >= 8030 && r < 8040) { b->color = g_bxCol[r - 8030]; BxSave(b); }
    else if (r == 8040) { WCHAR nm[40]; lstrcpynW(nm, b->name, 40); if (InputBox(g_hwnd, L"重命名盒子", L"盒子名称：", nm, 40, NULL, NULL, 0) && nm[0]) { lstrcpynW(b->name, nm, 40); BxSave(b); } }
    else if (r >= 8050 && r < 8059) { b->cols = r - 8050; BxSave(b); }
    else if (r >= 8060 && r < 8067) { b->rows = r - 8060; BxSave(b); }
    else if (r >= 8070 && r < 8074) { b->sort = r - 8070; BxSave(b); }
    else if (r == 8075 || r == 8076) { b->view = r - 8075; BxSave(b); }
    else if (r >= 8090 && r < 8094) { static const int sz[4] = { 32, 40, 56, 72 }; b->isz = sz[r - 8090]; BxSave(b); }
    else if (r == 8080) { b->showExt = !b->showExt; BxSave(b); }
    else if (r == 8081 || r == 8082) { b->click1 = r == 8081; BxSave(b); }
    else if (r == 8083) { b->collOn = !b->collOn; BxSave(b); }
    else if (r == 8100) BxAutoOrganize();
    else if (r == 8101) BxSetPw(b);
    else if (r == 8102) { b->pw[0] = 0; b->qq[0] = 0; b->qa[0] = 0; BxSave(b); }
    else if (r == 8110) DcAddCard(DK_BOX);
    else if (r == 8120) { if (MessageBoxW(NULL, L"解散这个盒子？里面的图标会回到桌面。", b->name, MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) == IDYES) { BxForget(b->cid, TRUE); DcSlotKill(s); } }
}
/* ---- auto organise: one box per kind of desktop item, 3 sizes by count ---- */
static int BxKind(const WCHAR *p, DWORD attr) {
    if (attr & FILE_ATTRIBUTE_DIRECTORY) return 4;
    const WCHAR *e = PathFindExtensionW(p);
#define BXIN(list) { static const WCHAR *x[] = list; for (int i = 0; i < (int)(sizeof x / sizeof x[0]); i++) if (!lstrcmpiW(e, x[i])) return 
    { static const WCHAR *x[] = { L".exe", L".msi", L".bat", L".cmd", L".com", L".jar", L".ps1", L".appx" }; for (int i = 0; i < 8; i++) if (!lstrcmpiW(e, x[i])) return 0; }
    { static const WCHAR *x[] = { L".jpg", L".jpeg", L".png", L".gif", L".bmp", L".webp", L".tif", L".tiff", L".ico", L".heic", L".svg", L".raw", L".psd" }; for (int i = 0; i < 13; i++) if (!lstrcmpiW(e, x[i])) return 1; }
    { static const WCHAR *x[] = { L".mp3", L".wav", L".flac", L".aac", L".m4a", L".ogg", L".wma", L".mp4", L".mkv", L".avi", L".mov", L".wmv", L".flv", L".webm", L".mpg", L".mpeg", L".ts", L".rmvb", L".m4v" }; for (int i = 0; i < 19; i++) if (!lstrcmpiW(e, x[i])) return 2; }
    { static const WCHAR *x[] = { L".zip", L".rar", L".7z", L".tar", L".gz", L".bz2", L".xz", L".iso", L".cab", L".tgz", L".zst" }; for (int i = 0; i < 11; i++) if (!lstrcmpiW(e, x[i])) return 3; }
    if (!lstrcmpiW(e, L".lnk") || !lstrcmpiW(e, L".url")) return 5;
    return 6;
#undef BXIN
}
static void BxAutoOrganize(void) {
    static const WCHAR *nm[7] = { L"程序", L"图片", L"影音", L"压缩包", L"文件夹", L"快捷方式", L"文档" };
    if (MessageBoxW(NULL, L"把桌面上的图标按类型整理进盒子：程序、图片、影音、压缩包、文件夹、快捷方式、文档，每类一个盒子，桌面上不再显示它们。\n\n要继续吗？（以后可以对盒子“解散”，图标会回到桌面）", L"自动整理桌面", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) != IDYES) return;
    WCHAR **list[7]; int cnt[7] = { 0 };
    for (int k = 0; k < 7; k++) list[k] = (WCHAR **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR *) * BX_ITEMS);
    int dirs[2] = { CSIDL_DESKTOPDIRECTORY, CSIDL_COMMON_DESKTOPDIRECTORY };
    for (int d = 0; d < 2; d++) {
        WCHAR dir[MAX_PATH], pat[MAX_PATH]; WIN32_FIND_DATAW fd;
        if (SHGetFolderPathW(NULL, dirs[d], NULL, 0, dir) != S_OK) continue;
        lstrcpynW(pat, dir, MAX_PATH - 4); PathAppendW(pat, L"*");
        HANDLE h = FindFirstFileW(pat, &fd); if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (!lstrcmpW(fd.cFileName, L".") || !lstrcmpW(fd.cFileName, L"..") || (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) || !lstrcmpiW(fd.cFileName, L"desktop.ini")) continue;
            WCHAR f[MAX_PATH]; lstrcpynW(f, dir, MAX_PATH - 1); PathAppendW(f, fd.cFileName);
            int k = BxKind(f, fd.dwFileAttributes);
            if (list[k] && cnt[k] < BX_ITEMS) { list[k][cnt[k]] = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (lstrlenW(f) + 1) * 2); if (list[k][cnt[k]]) lstrcpyW(list[k][cnt[k]++], f); }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    for (int k = 0; k < 7; k++) {
        if (cnt[k]) {
            g_bxAddSize = cnt[k] <= 6 ? DS_S : cnt[k] <= 16 ? DS_M : DS_L;   /* few: small, some: medium, many: large */
            int si = DcAddCard(DK_BOX); g_bxAddSize = -1;
            if (si >= 0) { BoxSt *b = BxGet(g_dcs[si].cid[0]); if (b) { lstrcpyW(b->name, nm[k]); lstrcpyW(b->tname[0], L"全部"); for (int i = 0; i < cnt[k]; i++) BxAdd(b, 0, list[k][i], TRUE); BxSave(b); } }
        }
        for (int i = 0; i < cnt[k]; i++) HeapFree(GetProcessHeap(), 0, list[k][i]);
        if (list[k]) HeapFree(GetProcessHeap(), 0, list[k]);
    }
    DcSaveSlots();
}
