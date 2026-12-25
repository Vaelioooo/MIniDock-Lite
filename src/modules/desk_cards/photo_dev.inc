/* ======================= v2.9.5: photo wall card and connected-devices card =======================
   Every photo wall has its own id (cid, saved with the card) and its own settings in [DcCard] of the ini:
   c<cid>n = name, c<cid>s = sources (file | folder | URL, separated by |), c<cid>i = seconds between photos (0 = still), c<cid>f = fit (0 original, 1 stretch, 2 fill). */
static int DcAddCard(int kind);
#define PW_MAX 32
#define PW_FILES 256
typedef struct {
    DWORD cid; WCHAR name[40], src[1500]; int iv, fit;
    WCHAR **files; int nf, idx; DWORD last, listTick; BOOL dirty;
    GpBitmap *bmp; int bw, bh, bidx, bfit;   /* the current photo, already scaled to the card (original is freed at once) */
} PwSt;
static PwSt g_pw[PW_MAX];
static DWORD DcNewCid(void) { static DWORD n; DWORD c = (GetTickCount() * 2654435761u) ^ (GetCurrentProcessId() << 7) ^ (++n * 40503u); return c ? c : 1; }
static void PwKey(DWORD cid, const WCHAR *k, WCHAR *out) { wsprintfW(out, L"c%08X%s", cid, k); }
static void PwFree(PwSt *p) {
    if (p->bmp) { GdipDisposeImage((GpImage *)p->bmp); p->bmp = NULL; }
    if (p->files) { for (int i = 0; i < p->nf; i++) HeapFree(GetProcessHeap(), 0, p->files[i]); HeapFree(GetProcessHeap(), 0, p->files); p->files = NULL; }
    p->nf = 0;
}
static void PwSave(PwSt *p) {
    WCHAR k[24], v[16];
    PwKey(p->cid, L"n", k); WritePrivateProfileStringW(L"DcCard", k, p->name[0] ? p->name : NULL, g_ini);
    PwKey(p->cid, L"s", k); WritePrivateProfileStringW(L"DcCard", k, p->src[0] ? p->src : NULL, g_ini);
    PwKey(p->cid, L"i", k); wsprintfW(v, L"%d", p->iv); WritePrivateProfileStringW(L"DcCard", k, v, g_ini);
    PwKey(p->cid, L"f", k); wsprintfW(v, L"%d", p->fit); WritePrivateProfileStringW(L"DcCard", k, v, g_ini);
}
static PwSt *PwGet(DWORD cid) {
    PwSt *free_ = NULL;
    for (int i = 0; i < PW_MAX; i++) { if (g_pw[i].cid == cid) return &g_pw[i]; if (!g_pw[i].cid && !free_) free_ = &g_pw[i]; }
    if (!free_) return NULL;
    ZeroMemory(free_, sizeof *free_); free_->cid = cid;
    WCHAR k[24]; PwKey(cid, L"n", k); GetPrivateProfileStringW(L"DcCard", k, L"", free_->name, 40, g_ini);
    PwKey(cid, L"s", k); GetPrivateProfileStringW(L"DcCard", k, L"", free_->src, 1500, g_ini);
    PwKey(cid, L"i", k); free_->iv = GetPrivateProfileIntW(L"DcCard", k, 8, g_ini);
    PwKey(cid, L"f", k); free_->fit = GetPrivateProfileIntW(L"DcCard", k, 2, g_ini);
    free_->dirty = TRUE;
    return free_;
}
static void PwForget(DWORD cid) {   /* a removed card: drop its memory and its ini keys */
    for (int i = 0; i < PW_MAX; i++) if (g_pw[i].cid == cid) { PwFree(&g_pw[i]); ZeroMemory(&g_pw[i], sizeof g_pw[i]); }
    const WCHAR *k2[] = { L"n", L"s", L"i", L"f" }; WCHAR k[24];
    for (int j = 0; j < 4; j++) { PwKey(cid, k2[j], k); WritePrivateProfileStringW(L"DcCard", k, NULL, g_ini); }
}
static BOOL PwIsImg(const WCHAR *f) { const WCHAR *e = PathFindExtensionW(f); static const WCHAR *x[] = { L".jpg", L".jpeg", L".png", L".bmp", L".gif", L".tif", L".tiff", L".ico" }; for (int i = 0; i < 8; i++) if (!lstrcmpiW(e, x[i])) return TRUE; return FALSE; }
static void PwCachePath(const WCHAR *url, WCHAR *out) {
    DWORD h = 5381; for (const WCHAR *c = url; *c; c++) h = h * 33 + *c;
    WCHAR d[MAX_PATH]; GetTempPathW(MAX_PATH, d); lstrcatW(d, L"MiniDockPW"); CreateDirectoryW(d, NULL);
    wsprintfW(out, L"%s\\%08X.img", d, h);
}
typedef struct { WCHAR url[1024]; WCHAR file[MAX_PATH]; } PwDl;
static DWORD WINAPI PwDlThread(LPVOID pv) {
    PwDl *d = (PwDl *)pv; URLDownloadToFileW(NULL, d->url, d->file, 0, NULL);
    HeapFree(GetProcessHeap(), 0, d); return 0;
}
static void PwAddFile(PwSt *p, const WCHAR *f) {
    if (p->nf >= PW_FILES) return;
    WCHAR *c = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (lstrlenW(f) + 1) * sizeof(WCHAR)); if (!c) return;
    lstrcpyW(c, f); p->files[p->nf++] = c;
}
static void PwResolve(PwSt *p) {   /* sources -> the list of image files (URLs are downloaded in the background, then appear on the next resolve) */
    if (p->bmp) { GdipDisposeImage((GpImage *)p->bmp); p->bmp = NULL; }
    if (p->files) { for (int i = 0; i < p->nf; i++) HeapFree(GetProcessHeap(), 0, p->files[i]); p->nf = 0; }
    else p->files = (WCHAR **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WCHAR *) * PW_FILES);
    if (!p->files) return;
    WCHAR *s = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, sizeof p->src); if (!s) return;
    lstrcpyW(s, p->src);
    for (WCHAR *q = s; q && *q; ) {
        WCHAR *e = StrChrW(q, L'|'); if (e) *e++ = 0;
        StrTrimW(q, L" \t\"");
        if (!_wcsnicmp(q, L"http://", 7) || !_wcsnicmp(q, L"https://", 8)) {
            WCHAR cf[MAX_PATH]; PwCachePath(q, cf);
            if (GetFileAttributesW(cf) != INVALID_FILE_ATTRIBUTES) PwAddFile(p, cf);
            else { PwDl *d = (PwDl *)HeapAlloc(GetProcessHeap(), 0, sizeof *d); if (d) { lstrcpynW(d->url, q, 1024); lstrcpyW(d->file, cf); HANDLE th = CreateThread(NULL, 0, PwDlThread, d, 0, NULL); if (th) CloseHandle(th); else HeapFree(GetProcessHeap(), 0, d); } }
        } else if (PathIsDirectoryW(q)) {
            WCHAR pat[MAX_PATH]; WIN32_FIND_DATAW fd; lstrcpynW(pat, q, MAX_PATH - 4); PathAppendW(pat, L"*");
            HANDLE h = FindFirstFileW(pat, &fd);
            if (h != INVALID_HANDLE_VALUE) { do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && PwIsImg(fd.cFileName)) { WCHAR f[MAX_PATH]; lstrcpynW(f, q, MAX_PATH - 1); PathAppendW(f, fd.cFileName); PwAddFile(p, f); } } while (FindNextFileW(h, &fd)); FindClose(h); }
        } else if (q[0]) PwAddFile(p, q);
        q = e;
    }
    HeapFree(GetProcessHeap(), 0, s);
    if (p->idx >= p->nf) p->idx = 0;
    p->dirty = FALSE; p->listTick = GetTickCount();
}
static void PwBuild(PwSt *p, int w, int h) {   /* load the current photo, scale it to the card once, free the original */
    if (p->bmp) { GdipDisposeImage((GpImage *)p->bmp); p->bmp = NULL; }
    if (!p->nf || w < 8 || h < 8) return;
    GpBitmap *im = NULL;
    for (int t = 0; t < p->nf && !im; t++) { if (GdipCreateBitmapFromFile(p->files[p->idx], &im) != 0 || !im) { im = NULL; p->idx = (p->idx + 1) % p->nf; } }
    if (!im) return;
    UINT iw = 0, ih = 0; GdipGetImageWidth((GpImage *)im, &iw); GdipGetImageHeight((GpImage *)im, &ih);
    GpBitmap *bm = NULL; GdipCreateBitmapFromScan0(w, h, 0, PXF_PARGB, NULL, &bm);
    if (bm && iw && ih) {
        GpGraphics *g = NULL; GdipGetImageGraphicsContext((GpImage *)bm, &g);
        if (g) {
            GdipSetInterpolationMode(g, 7); GdipGraphicsClear(g, 0x00000000);   /* transparent: no black letter-box around a small photo */
            GpImageAttributes *ia = NULL; GdipCreateImageAttributes(&ia); if (ia) GdipSetImageAttributesWrapMode(ia, 3, 0, FALSE);   /* edge pixels repeat instead of fading to black */
            float dw, dh, sx = 0, sy = 0, sw = (float)iw, sh = (float)ih;
            if (p->fit == 1) { dw = (float)w; dh = (float)h; GdipDrawImageRectRect(g, (GpImage *)im, 0, 0, (REAL)w, (REAL)h, 0, 0, (REAL)iw, (REAL)ih, 2, NULL, NULL, NULL); }
            else if (p->fit == 2) {   /* fill: cover the card, crop the overflow */
                float k = (float)w / iw > (float)h / ih ? (float)w / iw : (float)h / ih;
                sw = w / k; sh = h / k; sx = (iw - sw) / 2; sy = (ih - sh) / 2;
                GdipDrawImageRectRect(g, (GpImage *)im, 0, 0, (float)w, (float)h, sx, sy, sw, sh, 2, ia, NULL, NULL);
            } else {   /* original size, centred (cropped if bigger) */
                dw = (float)iw; dh = (float)ih; GdipDrawImageRectRect(g, (GpImage *)im, (w - dw) / 2, (h - dh) / 2, dw, dh, 0, 0, (float)iw, (float)ih, 2, ia, NULL, NULL);
            }
            if (ia) GdipDisposeImageAttributes(ia);
            GdipDeleteGraphics(g);
        }
    }
    GdipDisposeImage((GpImage *)im);
    p->bmp = bm; p->bw = w; p->bh = h; p->bidx = p->idx; p->bfit = p->fit;
}
static void DcDrawPhoto(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    (void)size;
    if (!s->cid[ci]) s->cid[ci] = DcNewCid();
    PwSt *p = PwGet(s->cid[ci]); DWORD now = GetTickCount();
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_PHOTO, ci);
    if (!p) return;
    if (p->dirty || (p->nf < 1 && p->src[0] && now - p->listTick > 5000)) PwResolve(p);   /* a URL that was still downloading */
    if (p->nf > 1 && p->iv > 0 && now - p->last >= (DWORD)p->iv * 1000) { p->idx = (p->idx + 1) % p->nf; p->last = now; }
    else if (!p->last) p->last = now;
    if (p->nf && (!p->bmp || p->bw != (int)w || p->bh != (int)h || p->bidx != p->idx || p->bfit != p->fit)) PwBuild(p, (int)w, (int)h);
    if (p->bmp) {
        {   /* a texture brush through a smooth rounded path: smooth corners and no dark rim at the edge */
            GpBrush *tb = NULL;
            if (GdipCreateTexture((GpImage *)p->bmp, 4, &tb) == 0 && tb) { GdipTranslateTextureTransform(tb, x, y, 0); FillRoundRect(g, tb, x + 0.5f, y + 0.5f, w - 1.f, h - 1.f, (float)Sc(g_dcRad)); GdipDeleteBrush(tb); }
        }
        if (p->name[0]) { DcRR(g, ARGBC(90, 0, 0, 0), x + Sc(8), y + h - Sc(28), (float)Sc(10) + TextWidth(g, p->name, g_font), (float)Sc(20), (float)Sc(10)); DcTx(g, p->name, Sc(11), 1, x + Sc(13), y + h - Sc(28), w - Sc(20), (float)Sc(20), ARGBC(255, 255, 255, 255), 0); }
    } else {
        DcTx(g, p->src[0] ? L"正在加载照片…" : (p->name[0] ? p->name : L"照片墙"), (int)(h * 0.12f > Sc(15) ? Sc(15) : h * 0.12f), 1, x, y + h * 0.36f, w, h * 0.14f, L->ink, 1);
        if (!p->src[0]) DcTx(g, L"右键 → 添加照片", Sc(12), 0, x, y + h * 0.52f, w, h * 0.14f, L->sub, 1);
    }
}
static void DcPhotoNext(DcSlot *s, int ci) { PwSt *p = s->cid[ci] ? PwGet(s->cid[ci]) : NULL; if (p && p->nf > 1) { p->idx = (p->idx + 1) % p->nf; p->last = GetTickCount(); } }
static void DcPhotoMenuAdd(CmItem *m, int *pn, CmItem *iv, CmItem *ft, DcSlot *s, int ci) {
    PwSt *p = s->cid[ci] ? PwGet(s->cid[ci]) : NULL; int n = *pn, ni = 0, nf = 0; if (!p) return;
    static const int secs[] = { 0, 3, 5, 8, 15, 30, 60, 300 };
    for (int i = 0; i < 8; i++) { WCHAR t[24]; if (secs[i]) wsprintfW(t, L"每 %d 秒", secs[i]); else lstrcpyW(t, L"不轮播"); ni = CmAdd(iv, ni, 7110 + i, t, p->iv == secs[i] ? CM_CHECK : 0); }
    nf = CmAdd(ft, nf, 7120, L"原尺寸", p->fit == 0 ? CM_CHECK : 0); nf = CmAdd(ft, nf, 7121, L"拉伸", p->fit == 1 ? CM_CHECK : 0); nf = CmAdd(ft, nf, 7122, L"填充（裁掉多余部分）", p->fit == 2 ? CM_CHECK : 0);
    n = CmAdd(m, n, 7100, L"添加照片…（可多选）", 0); n = CmAdd(m, n, 7101, L"添加文件夹…", 0); n = CmAdd(m, n, 7102, L"输入照片链接…", 0); n = CmAdd(m, n, 7103, L"清空所有照片", 0);
    n = CmAddSub(m, n, L"轮播间隔", iv, ni); n = CmAddSub(m, n, L"显示方式", ft, nf);
    n = CmAdd(m, n, 7130, L"重命名这张照片墙…", 0); n = CmAdd(m, n, 7131, L"再添加一张照片墙", 0);
    n = CmAdd(m, n, 0, L"", CM_SEP);
    *pn = n;
}
static void PwAppendSrc(PwSt *p, const WCHAR *add) {
    if (lstrlenW(p->src) + lstrlenW(add) + 2 >= 1500) { MessageBoxW(NULL, L"照片来源太多了，请用文件夹来收纳。", L"MiniDock", MB_OK | MB_ICONINFORMATION); return; }
    if (p->src[0]) lstrcatW(p->src, L"|"); lstrcatW(p->src, add);
    p->dirty = TRUE; PwSave(p);
}
static void DcPhotoCmd(DcSlot *s, int ci, int r) {
    PwSt *p = s->cid[ci] ? PwGet(s->cid[ci]) : NULL; if (!p) return;
    static const int secs[] = { 0, 3, 5, 8, 15, 30, 60, 300 };
    if (r == 7100) {
        static WCHAR buf[8192]; OPENFILENAMEW o; ZeroMemory(&o, sizeof o); buf[0] = 0;
        o.lStructSize = sizeof o; o.lpstrFilter = L"图片\0*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff\0所有文件\0*.*\0"; o.lpstrFile = buf; o.nMaxFile = 8192;
        o.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        if (GetOpenFileNameW(&o)) {
            const WCHAR *dir = buf, *f = buf + lstrlenW(buf) + 1;
            if (!*f) PwAppendSrc(p, dir);   /* a single file: buf is the full path */
            else for (; *f; f += lstrlenW(f) + 1) { WCHAR full[MAX_PATH]; lstrcpynW(full, dir, MAX_PATH - 1); PathAppendW(full, f); PwAppendSrc(p, full); }
        }
    } else if (r == 7101) {
        BROWSEINFOW bi; ZeroMemory(&bi, sizeof bi); WCHAR d[MAX_PATH]; bi.pszDisplayName = d; bi.lpszTitle = L"选择照片文件夹"; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        LPITEMIDLIST pid = SHBrowseForFolderW(&bi);
        if (pid) { if (SHGetPathFromIDListW(pid, d)) PwAppendSrc(p, d); CoTaskMemFree(pid); }
    } else if (r == 7102) { WCHAR u[600] = L""; if (InputBox(g_hwnd, L"照片链接", L"图片网址（http:// 或 https:// 开头）：", u, 600, NULL, NULL, 0) && u[0]) PwAppendSrc(p, u); }
    else if (r == 7103) { p->src[0] = 0; p->dirty = TRUE; p->idx = 0; PwSave(p); }
    else if (r >= 7110 && r < 7118) { p->iv = secs[r - 7110]; PwSave(p); }
    else if (r >= 7120 && r < 7123) { p->fit = r - 7120; PwSave(p); }
    else if (r == 7130) { WCHAR nm[40]; lstrcpynW(nm, p->name, 40); if (InputBox(g_hwnd, L"重命名", L"照片墙名称（显示在照片左下角，留空则不显示）：", nm, 40, NULL, NULL, 0)) { lstrcpynW(p->name, nm, 40); PwSave(p); } }
    else if (r == 7131) DcAddCard(DK_PHOTO);
}

/* ---------------- connected devices (Bluetooth) ---------------- */
typedef struct { WCHAR name[44]; int batt, type; } DevEnt;   /* batt -1: the device does not report it */
static DevEnt g_dev[12]; static int g_ndev; static DWORD g_devTick; static volatile LONG g_devBusy;
static int DevType(const WCHAR *n) {
    static const struct { const WCHAR *k; int t; } m[] = { { L"airpods", 0 }, { L"buds", 0 }, { L"headphone", 0 }, { L"headset", 0 }, { L"earphone", 0 }, { L"earbuds", 0 }, { L"耳机", 0 }, { L"wh-", 0 }, { L"wf-", 0 },
        { L"keyboard", 1 }, { L"键盘", 1 }, { L"mouse", 2 }, { L"鼠标", 2 }, { L"trackpad", 2 }, { L"mx master", 2 }, { L"speaker", 3 }, { L"soundbar", 3 }, { L"音箱", 3 }, { L"音响", 3 }, { L"sound", 3 }, { L"boom", 3 },
        { L"controller", 4 }, { L"gamepad", 4 }, { L"xbox", 4 }, { L"dualsense", 4 }, { L"dualshock", 4 }, { L"joy-con", 4 }, { L"手柄", 4 } };
    for (int i = 0; i < (int)(sizeof m / sizeof m[0]); i++) if (StrStrIW(n, m[i].k)) return m[i].t;
    return 5;
}
static DWORD WINAPI DevThread(LPVOID pv) {
    (void)pv; DevEnt tmp[12]; int nt = 0;
    typedef struct { WCHAR name[44]; int batt, conn; ULONGLONG addr; } SuEnt;   /* what SetupAPI knows: battery level, connected flag, address */
    SuEnt su[40]; int ns = 0;
    static const WCHAR *en[2] = { L"BTHENUM", L"BTHLE" };
    DEVPROPKEY kBat = { { 0x104EA319, 0x6EE2, 0x4701, { 0xBD, 0x47, 0x8D, 0xDB, 0xF4, 0x25, 0xBB, 0xE5 } }, 2 };
    DEVPROPKEY kCon = { { 0x83DA6326, 0x97A6, 0x4088, { 0x94, 0x53, 0xA1, 0x92, 0x3F, 0x57, 0x3E, 0x29 } }, 15 };
    for (int e = 0; e < 2; e++) {
        HDEVINFO h = SetupDiGetClassDevsW(NULL, en[e], NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
        if (h == INVALID_HANDLE_VALUE) continue;
        SP_DEVINFO_DATA d; d.cbSize = sizeof d;
        for (DWORD i = 0; SetupDiEnumDeviceInfo(h, i, &d) && ns < 40; i++) {
            WCHAR id[200]; if (!SetupDiGetDeviceInstanceIdW(h, &d, id, 200, NULL)) continue;
            const WCHAR *dv = StrStrIW(id, L"\\DEV_"); if (!dv) continue;
            SuEnt *u = &su[ns]; ZeroMemory(u, sizeof *u); u->batt = -1;
            { unsigned long long ad = 0; if (swscanf(dv + 5, L"%12llx", &ad) == 1) u->addr = ad; }
            DEVPROPTYPE ty; BYTE b[8] = { 0 }; DWORD need = 0;
            if (SetupDiGetDevicePropertyW(h, &d, &kCon, &ty, b, sizeof b, &need, 0) && b[0]) u->conn = 1;
            BYTE bb = 0; if (SetupDiGetDevicePropertyW(h, &d, &kBat, &ty, &bb, 1, &need, 0)) u->batt = bb;
            WCHAR nm[100] = L""; if (!SetupDiGetDeviceRegistryPropertyW(h, &d, SPDRP_FRIENDLYNAME, NULL, (BYTE *)nm, sizeof nm, NULL)) SetupDiGetDeviceRegistryPropertyW(h, &d, SPDRP_DEVICEDESC, NULL, (BYTE *)nm, sizeof nm, NULL);
            lstrcpynW(u->name, nm, 44); ns++;
        }
        SetupDiDestroyDeviceInfoList(h);
    }
    /* the connected devices: the same call the control centre's Bluetooth list uses (BluetoothFindFirstDevice) */
    BLUETOOTH_DEVICE_SEARCH_PARAMS sp; ZeroMemory(&sp, sizeof sp); sp.dwSize = sizeof sp;
    sp.fReturnAuthenticated = TRUE; sp.fReturnRemembered = TRUE; sp.fReturnConnected = TRUE; sp.fIssueInquiry = FALSE; sp.cTimeoutMultiplier = 1;
    BLUETOOTH_DEVICE_INFO di; ZeroMemory(&di, sizeof di); di.dwSize = sizeof di;
    HBLUETOOTH_DEVICE_FIND f = BluetoothFindFirstDevice(&sp, &di);
    if (f) {
        do {
            { BLUETOOTH_DEVICE_INFO d2 = di; if (BluetoothGetDeviceInfo(NULL, &d2) == ERROR_SUCCESS) di.fConnected = d2.fConnected; }   /* the search result can carry a stale connected flag: refresh it */
            if (di.fConnected && nt < 12) {
                int bat = -1; for (int q = 0; q < ns; q++) if (su[q].addr == di.Address.ullLong && su[q].batt >= 0) bat = su[q].batt;
                lstrcpynW(tmp[nt].name, di.szName[0] ? di.szName : L"Bluetooth 设备", 44); tmp[nt].batt = bat; tmp[nt].type = DevType(tmp[nt].name); nt++;
            }
            ZeroMemory(&di, sizeof di); di.dwSize = sizeof di;
        } while (BluetoothFindNextDevice(f, &di));
        BluetoothFindDeviceClose(f);
    }
    for (int q = 0; q < ns && nt < 12; q++) {   /* Bluetooth LE devices (many mice / keyboards / pads) are not in that list: SetupAPI knows them */
        if (!su[q].conn || !su[q].name[0]) continue;
        int dup = 0; for (int k = 0; k < nt; k++) if (!lstrcmpiW(tmp[k].name, su[q].name)) dup = 1;
        if (dup) continue;
        lstrcpynW(tmp[nt].name, su[q].name, 44); tmp[nt].batt = su[q].batt; tmp[nt].type = DevType(su[q].name); nt++;
    }
    memcpy(g_dev, tmp, sizeof(DevEnt) * nt); g_ndev = nt; g_devTick = GetTickCount() | 1;
    InterlockedExchange(&g_devBusy, 0);
    return 0;
}
static void DcDrawDev(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    DWORD now = GetTickCount();
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_DEV, ci);
    if ((!g_devTick || now - g_devTick > 20000) && !InterlockedCompareExchange(&g_devBusy, 1, 0)) { HANDLE th = CreateThread(NULL, 0, DevThread, NULL, 0, NULL); if (th) CloseHandle(th); else g_devBusy = 0; }
    int cols = size == DS_T ? 3 : size == DS_M ? 4 : 2, rows = size == DS_T ? 1 : size == DS_L ? 4 : 2;
    float pad = (float)Sc(10), cw = (w - pad * 2) / cols, rh = (h - pad * 2) / rows;
    ARGB tr = L->dark ? ARGBC(46, 255, 255, 255) : ARGBC(40, 0, 0, 0);
    if (!g_devTick) { DcTx(g, L"正在查找设备…", Sc(13), 0, x, y, w, h, L->sub, 1); return; }
    if (!g_ndev) { DcTx(g, L"没有已连接的蓝牙设备", size == DS_T ? Sc(12) : Sc(14), 1, x, y, w, h, L->sub, 1); return; }
    for (int i = 0; i < g_ndev && i < cols * rows; i++) {
        const DevEnt *d = &g_dev[i]; float cx = x + pad + (i % cols) * cw, cy = y + pad + (i / cols) * rh;
        float is = rh * (size == DS_T ? 0.46f : 0.40f); if (is > cw * 0.5f) is = cw * 0.5f;
        ARGB ac = d->batt >= 0 && d->batt <= 20 ? ARGBC(255, 255, 69, 58) : ARGBC(255, 48, 209, 88);
        static const int gl[] = { 23, 71, 72, 70, -1, -1 };
        float gx = cx + (cw - is) / 2, gy = cy + rh * 0.04f;
        if (gl[d->type] >= 0) CcGlyph(g, gl[d->type], gx, gy, is, DcK(L->ink));
        else if (d->type == 4) { StrokeRR(g, DcK(L->ink), is * 0.085f, gx + is * 0.08f, gy + is * 0.28f, is * 0.84f, is * 0.48f, is * 0.22f); FillRR(g, DcK(L->ink), gx + is * 0.26f, gy + is * 0.44f, is * 0.18f, is * 0.06f, is * 0.02f); FillRR(g, DcK(L->ink), gx + is * 0.32f, gy + is * 0.38f, is * 0.06f, is * 0.18f, is * 0.02f); FillRR(g, DcK(L->ink), gx + is * 0.64f, gy + is * 0.44f, is * 0.1f, is * 0.1f, is * 0.05f); }
        else DcTx(g, L"ᛒ", (int)is, 1, gx, gy, is, is, DcK(L->ink), 1);
        WCHAR t[16]; if (d->batt >= 0) wsprintfW(t, L"%d%%", d->batt); else lstrcpyW(t, L"已连接");
        float ty = gy + is + rh * 0.02f;
        DcTx(g, t, (int)(rh * (size == DS_T ? 0.17f : 0.15f)), 1, cx, ty, cw, rh * 0.2f, d->batt >= 0 ? ac : L->sub, 1);
        if (d->batt >= 0 && size != DS_T) { float bw = cw * 0.6f; DcRR(g, tr, cx + (cw - bw) / 2, ty + rh * 0.2f, bw, (float)Sc(4), 2.f); DcRR(g, ac, cx + (cw - bw) / 2, ty + rh * 0.2f, bw * d->batt / 100.f, (float)Sc(4), 2.f); }
        if (size != DS_T) { WCHAR sn[44]; DcFit(g, d->name, DcFont(Sc(11), 0), cw - Sc(6), sn, 44); DcTx(g, sn, Sc(11), 0, cx, ty + rh * 0.28f, cw, rh * 0.18f, L->sub, 1); }
    }
}

/* ---------------- custom desktop card: a set of the user's custom widgets on the desktop ---------------- */
static struct { DWORD cid; int mask; } g_cuM[32];
static int CuMask(DWORD cid) {
    for (int i = 0; i < 32; i++) if (g_cuM[i].cid == cid) return g_cuM[i].mask;
    for (int i = 0; i < 32; i++) if (!g_cuM[i].cid) { WCHAR k[24]; PwKey(cid, L"m", k); g_cuM[i].cid = cid; g_cuM[i].mask = GetPrivateProfileIntW(L"DcCard", k, 255, g_ini); return g_cuM[i].mask; }
    return 255;
}
static void CuSetMask(DWORD cid, int mask) {
    for (int i = 0; i < 32; i++) if (g_cuM[i].cid == cid) g_cuM[i].mask = mask;
    WCHAR k[24], v[16]; PwKey(cid, L"m", k); wsprintfW(v, L"%d", mask); WritePrivateProfileStringW(L"DcCard", k, v, g_ini);
}
static BOOL DcAnyCw(void) { for (int i = 0; i < CW_N; i++) if (CwOn(i)) return TRUE; return FALSE; }
static int CuCap(int size) { return size == DS_T ? 2 : size == DS_S ? 4 : 8; }   /* 2x1: 2, 2x2: 4, 4x2 / 4x4: all (at most 8 custom widgets exist) */
static void DcDrawCust(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    if (!s->cid[ci]) s->cid[ci] = DcNewCid();
    int mask = CuMask(s->cid[ci]), cap = CuCap(size), list[8], n = 0;
    for (int i = 0; i < CW_N && n < cap; i++) if ((mask >> i & 1) && CwOn(i)) list[n++] = i;
    if (!n) { DcTx(g, L"右键 → 选择自定义小组件", Sc(12), 0, x, y, w, h, L->sub, 1); return; }
    int cols = size == DS_T ? 2 : size == DS_S ? 2 : 4, rows = (n + cols - 1) / cols; if (size == DS_L && rows < 2) rows = 2;
    if (size == DS_M || size == DS_L) cols = n <= 4 ? (n < 1 ? 1 : n) : 4;
    if (size == DS_S) cols = n <= 1 ? 1 : 2;
    rows = (n + cols - 1) / cols;
    float pad = (float)Sc(8), cw = (w - pad * 2) / cols, rh = (h - pad * 2) / (size == DS_T ? 1 : (size == DS_S ? 2 : (size == DS_M ? 2 : 4)));
    if (size == DS_L && rows < 4) rh = (h - pad * 2) / 2;
    for (int k = 0; k < n; k++) {
        const CcCust *c = &g_cw[list[k]].c; float cx = x + pad + (k % cols) * cw, cy = y + pad + (k / cols) * rh;
        float bs = (cw < rh ? cw : rh) * (size == DS_T ? 0.62f : 0.5f);
        DcRR(g, L->dark ? ARGBC(34, 255, 255, 255) : ARGBC(22, 0, 0, 0), cx + 2, cy + 2, cw - 4, rh - 4, (float)Sc(10));
        CcCustIcon(g, c, cx + cw / 2, cy + rh * (size == DS_T ? 0.5f : 0.40f), bs, L->ink);
        if (size != DS_T) { WCHAR t[40]; DcFit(g, c->name, DcFont(Sc(11), 0), cw - Sc(10), t, 40); DcTx(g, t, Sc(11), 0, cx, cy + rh * 0.68f, cw, rh * 0.26f, L->sub, 1); }
        DcHitAdd(s, cx + 2, cy + 2, cw - 4, rh - 4, DA_CW, list[k], ci);
    }
}
static void DcCustMenuAdd(CmItem *m, int *pn, CmItem *sub, DcSlot *s, int ci) {
    int mask = CuMask(s->cid[ci]), ns = 0, n = *pn;
    for (int i = 0; i < CW_N; i++) if (CwOn(i)) ns = CmAdd(sub, ns, 7200 + i, g_cw[i].c.name, (mask >> i & 1) ? CM_CHECK : 0);
    n = CmAddSub(m, n, L"选择自定义小组件", sub, ns);
    n = CmAdd(m, n, 7231, L"再添加一张自定义卡片", 0); n = CmAdd(m, n, 0, L"", CM_SEP);
    *pn = n;
}
