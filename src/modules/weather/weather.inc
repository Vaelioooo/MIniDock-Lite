/* ======================= weather (中国气象局 weather.cma.cn) =======================
   Data:   /api/autocomplete?q=城市      -> station id        (only when the user typed a city)
           /api/weather/view[?stationid] -> now + 7 days      (no id = the station of the public IP: auto location)
           /web/weather/ID.html          -> 3-hourly table
   Nothing exists while no weather widget / status item / card / pop-up is shown: no thread, no timer, no fonts, wininet not loaded.
   The request runs on a short-lived thread; its result is handed to the UI thread by a window message.
   NOTE: the build uses -mno-stack-arg-probe: keep every stack frame small (big buffers come from the heap). */
#include <stdlib.h>
#define WX_MSG (WM_APP + 70)
#define WX_FRESH (20u * 60u * 1000u)
#define WX_RETRY (60u * 1000u)
typedef struct { int hh, mi, code; float t; } WxHour;
typedef struct { int y, m, d, hi, lo, dc, nc; } WxDay;
typedef struct {
    int ok, nd, nh;
    WCHAR city[32], updated[24];
    char id[16];
    float temp, lat, lon, tz;
    WxDay day[7]; WxHour hour[8];
} WxData;
typedef struct { HWND notify; WCHAR want[40]; char id[16]; int slot; WxData out; } WxJob;

/* v2.9.8: one weather slot per city. Slot 0 = the city of the dock widget / status bar / pop-up (empty = locate by network address);
   slots 1.. = the cities of desktop cards. The code below works on the current slot through the g_wx... names. */
typedef struct { WxData d; WCHAR city[40]; DWORD tick, tryTick, used; BOOL busy, fail, again; } WxSlot;
#define WX_SLOTS 8
static WxSlot g_wxs[WX_SLOTS];
static int g_wxCur;
#define g_wx (g_wxs[g_wxCur].d)
#define g_wxCity (g_wxs[g_wxCur].city)
#define g_wxTick (g_wxs[g_wxCur].tick)
#define g_wxTryTick (g_wxs[g_wxCur].tryTick)
#define g_wxBusy (g_wxs[g_wxCur].busy)
#define g_wxFail (g_wxs[g_wxCur].fail)
#define g_wxAgain (g_wxs[g_wxCur].again)
static HWND g_wxCtl;
static BOOL g_wxCityLoaded;
static int g_wxPopOpen;

static BOOL WxCardUsed(void);   /* desk_cards.inc */
static void WxCardsRedraw(void);
static void SbDraw(HWND h);

static void WxCityLoad(void) {
    if (g_wxCityLoaded) return;
    g_wxCityLoaded = TRUE;
    GetPrivateProfileStringW(L"Weather", L"City", L"", g_wxs[0].city, 40, g_ini);
}

/* ---------- network ---------- */
typedef void *(WINAPI *WxOpenF)(const WCHAR *, DWORD, const WCHAR *, const WCHAR *, DWORD);
typedef void *(WINAPI *WxUrlF)(void *, const WCHAR *, const WCHAR *, DWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *WxReadF)(void *, void *, DWORD, DWORD *);
typedef BOOL (WINAPI *WxCloseF)(void *);
typedef BOOL (WINAPI *WxOptF)(void *, DWORD, void *, DWORD);
static char *WxGet(const WCHAR *url, int cap) {   /* NUL-terminated heap copy of the body, or NULL */
    static HMODULE m;   /* loaded on the first request and kept: unloading wininet while its own threads wind down is not safe */
    if (!m) m = LoadLibraryExW(L"wininet.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!m) return NULL;
    WxOpenF io = (WxOpenF)(void *)GetProcAddress(m, "InternetOpenW");
    WxUrlF iu = (WxUrlF)(void *)GetProcAddress(m, "InternetOpenUrlW");
    WxReadF ir = (WxReadF)(void *)GetProcAddress(m, "InternetReadFile");
    WxCloseF ic = (WxCloseF)(void *)GetProcAddress(m, "InternetCloseHandle");
    WxOptF is = (WxOptF)(void *)GetProcAddress(m, "InternetSetOptionW");
    char *buf = NULL;
    if (io && iu && ir && ic) {
        void *s = io(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) MiniDock", 0 /* PRECONFIG: the system proxy */, NULL, NULL, 0);
        if (s) {
            DWORD ms = 12000;
            if (is) { is(s, 2 /* CONNECT_TIMEOUT */, &ms, sizeof ms); is(s, 6 /* RECEIVE_TIMEOUT */, &ms, sizeof ms); is(s, 5 /* SEND_TIMEOUT */, &ms, sizeof ms); }
            /* RELOAD | NO_CACHE_WRITE | NO_UI | SECURE */
            void *u = iu(s, url, NULL, 0, 0x80000000u | 0x04000000u | 0x00000200u | 0x00800000u, 0);
            if (u) {
                buf = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)cap + 1);
                if (buf) {
                    int n = 0; DWORD got = 0;
                    while (n < cap && ir(u, buf + n, (DWORD)(cap - n), &got) && got) n += (int)got;
                    buf[n] = 0;
                    if (!n) { HeapFree(GetProcessHeap(), 0, buf); buf = NULL; }
                }
                ic(u);
            }
            ic(s);
        }
    }
    return buf;
}

/* ---------- tiny JSON / HTML readers ---------- */
static const char *JsKey(const char *p, const char *end, const char *key) {   /* value that follows "key": inside [p,end) */
    if (!p) return NULL;
    size_t n = strlen(key);
    for (; (p = strstr(p, key)) != NULL && (!end || p < end); p += n) {
        if (p[-1] != '"' || p[n] != '"') continue;
        const char *q = p + n + 1;
        while (*q == ' ' || *q == ':' || *q == '\n' || *q == '\r' || *q == '\t') q++;
        return q;
    }
    return NULL;
}
static double JsNum(const char *p, const char *end, const char *key, double def) {
    const char *v = JsKey(p, end, key);
    if (!v) return def;
    if (*v == '"') v++;
    char *e = NULL; double d = strtod(v, &e);
    return e == v ? def : d;
}
static int HexV(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0; }
static const char *JsStrAt(const char *v, WCHAR *out, int cch) {   /* v points at the opening quote; returns past the closing one */
    out[0] = 0;
    if (!v || *v != '"') return v;
    char u8[192]; int n = 0;
    for (v++; *v && *v != '"'; v++) {
        unsigned c = (unsigned char)*v;
        if (c == '\\' && v[1]) {
            v++;
            if (*v == 'u' && v[1] && v[2] && v[3] && v[4]) {
                c = (HexV(v[1]) << 12) | (HexV(v[2]) << 8) | (HexV(v[3]) << 4) | HexV(v[4]); v += 4;
                if (n < 188) {
                    if (c < 0x80) u8[n++] = (char)c;
                    else if (c < 0x800) { u8[n++] = (char)(0xC0 | (c >> 6)); u8[n++] = (char)(0x80 | (c & 63)); }
                    else { u8[n++] = (char)(0xE0 | (c >> 12)); u8[n++] = (char)(0x80 | ((c >> 6) & 63)); u8[n++] = (char)(0x80 | (c & 63)); }
                }
                continue;
            }
            c = (unsigned char)*v;
        }
        if (n < 191) u8[n++] = (char)c;
    }
    int w = MultiByteToWideChar(CP_UTF8, 0, u8, n, out, cch - 1);
    out[w > 0 ? w : 0] = 0;
    return *v == '"' ? v + 1 : v;
}

static BOOL WxFindStation(const WCHAR *city, char *id, int cap) {
    char u8[128];
    if (!WideCharToMultiByte(CP_UTF8, 0, city, -1, u8, sizeof u8, NULL, NULL)) return FALSE;
    WCHAR url[512];
    int n = wsprintfW(url, L"https://weather.cma.cn/api/autocomplete?limit=10&q=");
    for (const unsigned char *p = (const unsigned char *)u8; *p && n < 500; p++) n += wsprintfW(url + n, L"%%%02X", *p);
    char *body = WxGet(url, 16 * 1024);
    if (!body) return FALSE;
    const char *p = strstr(body, "\"data\"");
    int best = 0;
    while (p && (p = strchr(p + 1, '|')) != NULL) {   /* each entry: "id|中文名|pinyin|country" */
        const char *a = p; while (a > body && a[-1] != '"') a--;
        WCHAR it[96];
        const char *next = JsStrAt(a - 1, it, 96);
        WCHAR *name = StrChrW(it, L'|');
        if (name) {
            *name++ = 0;
            WCHAR *py = StrChrW(name, L'|'); if (py) *py++ = 0;
            int score = 1 + (py && StrStrW(py, L"中国") ? 2 : 0) + (!lstrcmpW(name, city) ? 4 : 0);
            if (score > best) { best = score; WideCharToMultiByte(CP_UTF8, 0, it, -1, id, cap, NULL, NULL); }
        }
        p = next;
    }
    HeapFree(GetProcessHeap(), 0, body);
    return best > 0;
}

static BOOL WxParseView(const char *body, WxData *d) {
    const char *loc = strstr(body, "\"location\""), *daily = strstr(body, "\"daily\""), *now = strstr(body, "\"now\"");
    if (!loc || !daily || !now) return FALSE;
    const char *locEnd = strchr(loc, '}'), *nowEnd = strchr(now, '}');
    JsStrAt(JsKey(loc, locEnd, "name"), d->city, 32);
    WCHAR id[16]; JsStrAt(JsKey(loc, locEnd, "id"), id, 16);
    if (id[0]) WideCharToMultiByte(CP_UTF8, 0, id, -1, d->id, 16, NULL, NULL);
    d->lat = (float)JsNum(loc, locEnd, "latitude", 31.2);
    d->lon = (float)JsNum(loc, locEnd, "longitude", 121.5);
    d->tz = (float)JsNum(loc, locEnd, "timezone", 8);
    d->temp = (float)JsNum(now, nowEnd, "temperature", 9999);
    const char *p = strchr(daily, '[');
    const char *stop = p ? strchr(p, ']') : NULL;
    while (p && stop && d->nd < 7 && (p = strchr(p, '{')) != NULL && p < stop) {
        const char *e = strchr(p, '}'); if (!e) break;
        WxDay *x = &d->day[d->nd];
        WCHAR dt[16]; JsStrAt(JsKey(p, e, "date"), dt, 16);
        if (lstrlenW(dt) >= 10) { x->y = StrToIntW(dt); x->m = StrToIntW(dt + 5); x->d = StrToIntW(dt + 8); }
        double hi = JsNum(p, e, "high", 9999), lo = JsNum(p, e, "low", 9999);
        x->hi = hi >= 9000 ? 9999 : (int)floor(hi + 0.5); x->lo = lo >= 9000 ? 9999 : (int)floor(lo + 0.5);
        x->dc = (int)JsNum(p, e, "dayCode", 9999); x->nc = (int)JsNum(p, e, "nightCode", 9999);
        d->nd++; p = e;
    }
    WCHAR up[24]; JsStrAt(JsKey(body, NULL, "lastUpdate"), up, 24);
    if (lstrlenW(up) >= 16) lstrcpynW(d->updated, up + 11, 6); else lstrcpynW(d->updated, up, 24);
    return d->nd > 0;
}

/* first hour-table of the city page: row 0 times, then weather icons (.../w3.png) and temperatures */
static void WxParseHours(const char *html, WxData *d) {
    const char *t = strstr(html, "hourTable_0");
    if (!t) return;
    const char *tEnd = strstr(t, "</table>");
    if (!tEnd) return;
    const char *tr = t;
    int haveT = 0, haveC = 0, nt = 0;
    while ((tr = strstr(tr, "<tr")) != NULL && tr < tEnd) {
        const char *trEnd = strstr(tr, "</tr>"); if (!trEnd || trEnd > tEnd) trEnd = tEnd;
        const char *td = strstr(tr, "<td");
        if (td) td = strstr(td + 3, "<td");   /* skip the row title */
        int col = 0, kind = 0;
        while (td && td < trEnd && col < 8) {
            const char *c = strchr(td, '>'); if (!c) break;
            const char *ce = strstr(++c, "</td>"); if (!ce || ce > trEnd) break;
            while (c < ce && (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t')) c++;
            const char *png = strstr(c, ".png");
            const char *deg = strstr(c, "\xE2\x84\x83");
            if (col == 0) kind = (ce - c >= 5 && c[2] == ':') ? 1 : (png && png < ce) ? 2 : (deg && deg < ce) ? 3 : 0;
            if (kind == 1) { d->hour[col].hh = atoi(c); d->hour[col].mi = atoi(c + 3); haveT = col + 1; }
            else if (kind == 2 && png && png < ce) { const char *q = png; while (q > c && q[-1] >= '0' && q[-1] <= '9') q--; d->hour[col].code = atoi(q); haveC = col + 1; }
            else if (kind == 3) { d->hour[col].t = (float)strtod(c, NULL); nt = col + 1; }
            col++; td = strstr(ce, "<td");
        }
        tr = trEnd;
    }
    d->nh = haveT < haveC ? haveT : haveC;
    if (nt < d->nh) d->nh = nt;
}

static DWORD WINAPI WxThread(LPVOID p) {
    WxJob *j = (WxJob *)p;
    WxData *d = &j->out;
    char id[16] = "";
    BOOL go = TRUE;
    if (j->want[0]) {
        if (j->id[0]) lstrcpynA(id, j->id, 16);
        else if (!WxFindStation(j->want, id, 16)) {   /* "上海市" -> "上海" */
            WCHAR s[40]; lstrcpynW(s, j->want, 40);
            int n = lstrlenW(s);
            go = FALSE;
            if (n > 1 && (s[n - 1] == L'市' || s[n - 1] == L'区' || s[n - 1] == L'县')) { s[n - 1] = 0; go = WxFindStation(s, id, 16); }
        }
    }
    if (go) {
        WCHAR url[160];
        if (id[0]) wsprintfW(url, L"https://weather.cma.cn/api/weather/view?stationid=%S", id);
        else lstrcpyW(url, L"https://weather.cma.cn/api/weather/view");
        char *body = WxGet(url, 64 * 1024);
        if (body) {
            d->ok = WxParseView(body, d);
            HeapFree(GetProcessHeap(), 0, body);
        }
        if (d->ok && d->id[0]) {   /* the hourly strip (restored in 3.0.0) */
            wsprintfW(url, L"https://weather.cma.cn/web/weather/%S.html", d->id);
            char *h = WxGet(url, 768 * 1024);
            if (h) { WxParseHours(h, d); HeapFree(GetProcessHeap(), 0, h); }
        }
    }
    if (!PostMessageW(j->notify, WX_MSG, 0, (LPARAM)j)) HeapFree(GetProcessHeap(), 0, j);
    return 0;
}

/* ---------- life cycle ---------- */
static void WxFontsFree(void);
static BOOL WxInUse(void) { return g_wxPopOpen || (cfg.wxW && !gFsHidden) || (cfg.wxW && cfg.statusBar) || WxCardUsed(); }
static void WxRepaint(void) {
    Kick();
    if (g_sb && cfg.statusBar && IsWindowVisible(g_sb)) SbDraw(g_sb);
    WxCardsRedraw();
}
static void WxFetch(void) {
    if (!g_wxCtl) return;
    if (g_wxBusy) { g_wxAgain = TRUE; return; }
    WxJob *j = (WxJob *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WxJob));
    if (!j) return;
    WxCityLoad();
    j->notify = g_wxCtl; j->slot = g_wxCur;
    lstrcpynW(j->want, g_wxCity, 40);
    if (g_wxCity[0] && g_wx.ok) lstrcpynA(j->id, g_wx.id, 16);   /* the station is already known */
    g_wxBusy = TRUE; g_wxTryTick = GetTickCount();
    HANDLE th = CreateThread(NULL, 256 * 1024, WxThread, j, 0x00010000 /* STACK_SIZE_PARAM_IS_A_RESERVATION */, NULL);
    if (th) CloseHandle(th);
    else { g_wxBusy = FALSE; g_wxFail = TRUE; HeapFree(GetProcessHeap(), 0, j); }
}
static void WxMaybeFetch(void) {
    DWORD now = GetTickCount();
    if (g_wxBusy) return;
    if (g_wxFail || !g_wx.ok) { if (!g_wxTryTick || now - g_wxTryTick >= WX_RETRY) WxFetch(); }
    else if (now - g_wxTick >= WX_FRESH) WxFetch();
}
static LRESULT CALLBACK WxCtlProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WX_MSG) {
        WxJob *j = (WxJob *)l;
        int sv = g_wxCur; g_wxCur = j->slot >= 0 && j->slot < WX_SLOTS ? j->slot : 0;
        g_wxBusy = FALSE;
        WCHAR now[40]; lstrcpynW(now, g_wxCity, 40);
        if (!lstrcmpW(now, j->want)) {   /* the city was not changed while the request ran */
            g_wxFail = !j->out.ok;
            if (j->out.ok) { g_wx = j->out; g_wxTick = GetTickCount(); }
        } else g_wxAgain = TRUE;
        HeapFree(GetProcessHeap(), 0, j);
        if (g_wxAgain) { g_wxAgain = FALSE; WxFetch(); }
        g_wxCur = sv;
        WxRepaint();
        TrimMemSoon();
        return 0;
    }
    if (m == WM_TIMER) {
        if (!WxInUse()) { if (!g_wxBusy) { KillTimer(h, 1); g_wxCtl = NULL; DestroyWindow(h); WxFontsFree(); } return 0; }
        { DWORD nw = GetTickCount(); for (int i = 0; i < WX_SLOTS; i++) if (i == 0 || (g_wxs[i].city[0] && nw - g_wxs[i].used < 10 * 60 * 1000u)) { g_wxCur = i; WxMaybeFetch(); } g_wxCur = 0; }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void WxEnsure(void) {   /* called by every weather drawing: cheap when data is fresh */
    if (!g_wxCtl) {
        static BOOL reg;
        if (!reg) {
            WNDCLASSW wc; ZeroMemory(&wc, sizeof wc);
            wc.lpfnWndProc = WxCtlProc; wc.hInstance = g_inst; wc.lpszClassName = L"MiniDockWeather";
            reg = RegisterClassW(&wc) != 0;
        }
        g_wxCtl = CreateWindowExW(0, L"MiniDockWeather", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, g_inst, NULL);
        if (!g_wxCtl) return;
        SetTimer(g_wxCtl, 1, 30000, NULL);
    }
    WxCityLoad();
    WxMaybeFetch();
}
static void WxRefreshNow(void) { g_wxTryTick = 0; g_wxTick = 0; WxEnsure(); if (!g_wxBusy) WxFetch(); }
static void WxSetCity(const WCHAR *c) {
    lstrcpynW(g_wxCity, c, 40); g_wxCityLoaded = TRUE;
    WritePrivateProfileStringW(L"Weather", L"City", g_wxCity, g_ini);
    ZeroMemory(&g_wx, sizeof g_wx); g_wxFail = FALSE; g_wxTryTick = 0;
    if (g_wxBusy) g_wxAgain = TRUE; else WxEnsure();   /* nothing is cached now, so this starts the request */
    WxRepaint();
}
static const WCHAR *g_wxCities =
    L"北京:北京;天津:天津;河北:石家庄,唐山,秦皇岛,邯郸,邢台,保定,张家口,承德,沧州,廊坊,衡水;山西:太原,大同,阳泉,长治,晋城,朔州,晋中,运城,忻州,临汾,吕梁;内蒙古:呼和浩特,包头,乌海,赤峰,通辽,鄂尔多斯,呼伦贝尔,巴彦淖尔,乌兰察布;"
    L"辽宁:沈阳,大连,鞍山,抚顺,本溪,丹东,锦州,营口,阜新,辽阳,盘锦,铁岭,朝阳,葫芦岛;吉林:长春,吉林,四平,辽源,通化,白山,松原,白城,延吉;黑龙江:哈尔滨,齐齐哈尔,鸡西,鹤岗,双鸭山,大庆,伊春,佳木斯,七台河,牡丹江,黑河,绥化,漠河;"
    L"上海:上海;江苏:南京,无锡,徐州,常州,苏州,南通,连云港,淮安,盐城,扬州,镇江,泰州,宿迁;浙江:杭州,宁波,温州,嘉兴,湖州,绍兴,金华,衢州,舟山,台州,丽水;安徽:合肥,芜湖,蚌埠,淮南,马鞍山,淮北,铜陵,安庆,黄山,滁州,阜阳,宿州,六安,亳州,池州,宣城;"
    L"福建:福州,厦门,莆田,三明,泉州,漳州,南平,龙岩,宁德;江西:南昌,景德镇,萍乡,九江,新余,鹰潭,赣州,吉安,宜春,抚州,上饶;山东:济南,青岛,淄博,枣庄,东营,烟台,潍坊,济宁,泰安,威海,日照,临沂,德州,聊城,滨州,菏泽;"
    L"河南:郑州,开封,洛阳,平顶山,安阳,鹤壁,新乡,焦作,濮阳,许昌,漯河,三门峡,南阳,商丘,信阳,周口,驻马店;湖北:武汉,黄石,十堰,宜昌,襄阳,鄂州,荆门,孝感,荆州,黄冈,咸宁,随州,恩施;湖南:长沙,株洲,湘潭,衡阳,邵阳,岳阳,常德,张家界,益阳,郴州,永州,怀化,娄底;"
    L"广东:广州,深圳,珠海,汕头,佛山,韶关,湛江,肇庆,江门,茂名,惠州,梅州,汕尾,河源,阳江,清远,东莞,中山,潮州,揭阳,云浮;广西:南宁,柳州,桂林,梧州,北海,防城港,钦州,贵港,玉林,百色,河池,来宾,崇左;海南:海口,三亚;"
    L"重庆:重庆;四川:成都,自贡,攀枝花,泸州,德阳,绵阳,广元,遂宁,内江,乐山,南充,眉山,宜宾,广安,达州,雅安,巴中,资阳,西昌;贵州:贵阳,六盘水,遵义,安顺,毕节,铜仁;云南:昆明,曲靖,玉溪,保山,昭通,丽江,普洱,临沧,大理,西双版纳;西藏:拉萨,日喀则,昌都,林芝;"
    L"陕西:西安,铜川,宝鸡,咸阳,渭南,延安,汉中,榆林,安康,商洛;甘肃:兰州,嘉峪关,金昌,白银,天水,武威,张掖,平凉,酒泉,庆阳,定西;青海:西宁,海东,格尔木;宁夏:银川,石嘴山,吴忠,固原,中卫;新疆:乌鲁木齐,克拉玛依,吐鲁番,哈密,喀什,和田,伊宁,库尔勒;港澳台:香港,澳门,台北,高雄";
/* choose a city from the list (region -> province -> city): typing a name by hand picked the wrong station too often. FALSE = cancelled. out = "" means "locate by network" (or follow the global city for a card). */
static BOOL WxPickCity(WCHAR *out, int cch, BOOL forCard) {
    static const WCHAR *reg[8] = { L"华北", L"东北", L"华东", L"华中", L"华南", L"西南", L"西北", L"港澳台" };
    static const int cnt[8] = { 5, 3, 7, 3, 3, 5, 5, 1 };
    static WCHAR prov[40][10], *citv[40]; static int np;
    static WCHAR buf[2600];
    if (!np) {
        lstrcpynW(buf, g_wxCities, 2600);
        for (WCHAR *q = buf; q && *q && np < 40; ) {
            WCHAR *e = StrChrW(q, L';'); if (e) *e++ = 0;
            WCHAR *c = StrChrW(q, L':'); if (!c) { q = e; continue; }
            *c++ = 0; lstrcpynW(prov[np], q, 10); citv[np++] = c; q = e;
        }
    }
    static CmItem top[12], sub[8][10], cm[24];
    int n = 0, pi = 0, sn[8] = { 0 };
    n = CmAdd(top, n, 1, forCard ? L"跟随全局城市（默认）" : L"自动定位（按网络位置）", 0);
    n = CmAdd(top, n, 2, L"手动输入其他城市…", 0);
    n = CmAdd(top, n, 0, L"", CM_SEP);
    for (int r = 0; r < 8; r++) { for (int k = 0; k < cnt[r] && pi < np; k++, pi++) sn[r] = CmAdd(sub[r], sn[r], 100 + pi, prov[pi], 0); n = CmAddSub(top, n, reg[r], sub[r], sn[r]); }
    POINT p; GetCursorPos(&p);
    gMenuOpen = TRUE; int r1 = ShowMenu(top, n, p.x, p.y); gMenuOpen = FALSE;
    if (!r1) return FALSE;
    if (r1 == 1) { out[0] = 0; return TRUE; }
    if (r1 == 2) { WCHAR b[40] = L""; if (!InputBox(NULL, L"天气城市", L"城市名称：", b, 40, NULL, NULL, 0)) return FALSE; StrTrimW(b, L" \t"); lstrcpynW(out, b, cch); return TRUE; }
    int pv = r1 - 100; if (pv < 0 || pv >= np) return FALSE;
    WCHAR tmp[400]; lstrcpynW(tmp, citv[pv], 400); int cn = 0; WCHAR *names[24];
    for (WCHAR *q = tmp; q && *q && cn < 24; ) { WCHAR *e = StrChrW(q, L','); if (e) *e++ = 0; names[cn++] = q; q = e; }
    if (cn == 1) { lstrcpynW(out, names[0], cch); return TRUE; }
    int m = 0; for (int i = 0; i < cn; i++) m = CmAdd(cm, m, 1000 + i, names[i], 0);
    GetCursorPos(&p); gMenuOpen = TRUE; int r2 = ShowMenu(cm, m, p.x, p.y); gMenuOpen = FALSE;
    if (r2 < 1000 || r2 >= 1000 + cn) return FALSE;
    lstrcpynW(out, names[r2 - 1000], cch); return TRUE;
}
static void WxAskCity(void) {
    WCHAR b[40] = L"";
    if (WxPickCity(b, 40, FALSE)) { g_wxCur = 0; WxSetCity(b); }
}
/* a desktop card with its own city */
static struct { DWORD cid; WCHAR city[40]; } g_wxCC[24];
static const WCHAR *WxCardCity(DWORD cid) {
    for (int i = 0; i < 24; i++) if (g_wxCC[i].cid == cid) return g_wxCC[i].city;
    for (int i = 0; i < 24; i++) if (!g_wxCC[i].cid) { WCHAR k[24]; wsprintfW(k, L"c%08XW", cid); g_wxCC[i].cid = cid; GetPrivateProfileStringW(L"DcCard", k, L"", g_wxCC[i].city, 40, g_ini); return g_wxCC[i].city; }
    return L"";
}
static void WxCardSetCity(DWORD cid, const WCHAR *c) {
    WxCardCity(cid);
    for (int i = 0; i < 24; i++) if (g_wxCC[i].cid == cid) lstrcpynW(g_wxCC[i].city, c, 40);
    WCHAR k[24]; wsprintfW(k, L"c%08XW", cid); WritePrivateProfileStringW(L"DcCard", k, c[0] ? c : NULL, g_ini);
}
static int WxSlotFor(const WCHAR *city) {
    WxCityLoad();
    if (!city || !city[0] || !lstrcmpW(city, g_wxs[0].city)) return 0;
    int fr = -1, old = 1;
    for (int i = 1; i < WX_SLOTS; i++) { if (!lstrcmpW(g_wxs[i].city, city)) return i; if (!g_wxs[i].city[0] && fr < 0) fr = i; if (g_wxs[i].used < g_wxs[old].used) old = i; }
    int k = fr >= 0 ? fr : old; ZeroMemory(&g_wxs[k], sizeof g_wxs[k]); lstrcpynW(g_wxs[k].city, city, 40);
    return k;
}
static void WxSlotPush(const WCHAR *city) { g_wxCur = WxSlotFor(city); g_wxs[g_wxCur].used = GetTickCount() | 1; }
static void WxSlotPop(void) { g_wxCur = 0; }

/* ---------- what to show ---------- */
static const WCHAR *WxName(int c) {
    static const WCHAR *n[33] = { L"晴", L"多云", L"阴", L"阵雨", L"雷阵雨", L"雷阵雨伴冰雹", L"雨夹雪", L"小雨", L"中雨", L"大雨", L"暴雨", L"大暴雨", L"特大暴雨", L"阵雪", L"小雪", L"中雪", L"大雪", L"暴雪",
        L"雾", L"冻雨", L"沙尘暴", L"小到中雨", L"中到大雨", L"大到暴雨", L"暴雨到大暴雨", L"大暴雨到特大暴雨", L"小到中雪", L"中到大雪", L"大到暴雪", L"浮尘", L"扬沙", L"强沙尘暴", L"—" };
    if (c == 53) return L"霾";
    return n[c < 0 || c > 31 ? 32 : c];
}
/* sunrise / sunset in minutes after local midnight of the station */
static void WxSun(int *rise, int *set) {
    SYSTEMTIME st; GetLocalTime(&st);
    static const int md[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    double yd = md[(st.wMonth + 11) % 12] + st.wDay, rad = 3.14159265358979 / 180.0;
    double b = 2.0 * 3.14159265358979 * (yd - 81) / 364.0;
    double eot = 9.87 * sin(2 * b) - 7.53 * cos(b) - 1.5 * sin(b);
    double decl = 23.45 * rad * sin(2.0 * 3.14159265358979 * (284 + yd) / 365.0);
    double lat = (g_wx.ok ? g_wx.lat : 31.2) * rad, lon = g_wx.ok ? g_wx.lon : 121.5, tz = g_wx.ok ? g_wx.tz : 8;
    double c = (sin(-0.833 * rad) - sin(lat) * sin(decl)) / (cos(lat) * cos(decl));
    c = c < -1 ? -1 : c > 1 ? 1 : c;
    double ha = acos(c) / rad, noon = 720 - 4 * lon - eot + tz * 60;
    *rise = (int)(noon - 4 * ha); *set = (int)(noon + 4 * ha);
}
static BOOL WxNight(int minute) { int r, s; WxSun(&r, &s); return minute < r || minute >= s; }
static int WxNowMin(void) { SYSTEMTIME st; GetLocalTime(&st); return st.wHour * 60 + st.wMinute; }
static int WxNowCode(void) {
    if (!g_wx.ok) return 9999;
    if (g_wx.nh > 0) return g_wx.hour[0].code;
    int c = WxNight(WxNowMin()) ? g_wx.day[0].nc : g_wx.day[0].dc;
    return c > 60 ? g_wx.day[0].nc : c;
}
static void WxDeg(float v, WCHAR *o) { if (!g_wx.ok || v >= 9000) lstrcpyW(o, L"--°"); else wsprintfW(o, L"%d°", (int)floorf(v + 0.5f)); }
static int WxNowT(void) { return !g_wx.ok ? 9999 : g_wx.temp < 9000 ? (int)floorf(g_wx.temp + 0.5f) : g_wx.nh ? (int)floorf(g_wx.hour[0].t + 0.5f) : 9999; }
static void WxTempText(WCHAR *o) { int t = WxNowT(); if (t >= 9000) lstrcpyW(o, L"--°"); else wsprintfW(o, L"%d°", t); }
static const WCHAR *WxStatus(void) { WxCityLoad(); return g_wxFail ? (g_wxCity[0] ? L"获取失败 · 检查城市/网络" : L"获取失败 · 检查网络") : L"正在获取天气…"; }

/* ---------- icons ---------- */
static void WxFillE(GpGraphics *g, ARGB c, float cx, float cy, float r) {
    GpBrush *b = NULL;
    if (GdipCreateSolidFill(c, &b) == 0 && b) { GdipFillEllipse(g, b, cx - r, cy - r, 2 * r, 2 * r); GdipDeleteBrush(b); }
}
static void WxSeg(GpGraphics *g, ARGB c, float wd, float x1, float y1, float x2, float y2) {
    GpPen *p = MiPen(c, wd < 1.f ? 1.f : wd);
    if (p) { GdipDrawLine(g, p, x1, y1, x2, y2); GdipDeletePen(p); }
}
static void WxPoly(GpGraphics *g, ARGB c, const float *xy, int n) {
    GpPath *p = NULL; GpBrush *b = NULL;
    if (GdipCreatePath(0, &p) != 0 || !p) return;
    for (int i = 0; i < n; i++) { int k = (i + 1) % n; GdipAddPathLine(p, xy[i * 2], xy[i * 2 + 1], xy[k * 2], xy[k * 2 + 1]); }
    GdipClosePathFigure(p);
    if (GdipCreateSolidFill(c, &b) == 0 && b) { GdipFillPath(g, b, p); GdipDeleteBrush(b); }
    GdipDeletePath(p);
}
static void WxSunIco(GpGraphics *g, float cx, float cy, float s, ARGB c) {
    WxFillE(g, c, cx, cy, s * 0.21f);
    for (int i = 0; i < 8; i++) {
        float a = i * 0.785398f, ca = cosf(a), sa = sinf(a);
        WxSeg(g, c, s * 0.075f, cx + ca * s * 0.32f, cy + sa * s * 0.32f, cx + ca * s * 0.43f, cy + sa * s * 0.43f);
    }
}
static void WxMoonIco(GpGraphics *g, float cx, float cy, float s, ARGB c) {   /* crescent: outer circle arc + inner arc back */
    float xy[52]; float R = s * 0.36f;
    for (int i = 0; i <= 12; i++) { float a = (50.f + i * (240.f / 12.f)) * 0.0174533f; xy[i * 2] = cx + R * cosf(a); xy[i * 2 + 1] = cy + R * sinf(a); }
    float x0 = xy[0], y0 = xy[1], x1 = xy[24], y1 = xy[25];
    for (int i = 1; i < 12; i++) {   /* quadratic curve from the upper tip back to the lower one */
        float t = i / 12.f, u = 1.f - t, mx = cx + R * 0.05f - R * 0.22f, my = cy + R * 0.05f;
        xy[26 + (i - 1) * 2] = u * u * x1 + 2 * u * t * mx + t * t * x0;
        xy[27 + (i - 1) * 2] = u * u * y1 + 2 * u * t * my + t * t * y0;
    }
    WxPoly(g, c, xy, 24);
}
static void WxCloud(GpGraphics *g, float cx, float cy, float w, ARGB c) {
    FillRR(g, c, cx - w * 0.46f, cy - w * 0.02f, w * 0.92f, w * 0.34f, w * 0.17f);
    WxFillE(g, c, cx + w * 0.07f, cy - w * 0.04f, w * 0.245f);
    WxFillE(g, c, cx - w * 0.21f, cy + w * 0.04f, w * 0.165f);
}
/* one icon in a square of side s; mono != 0 draws everything in that colour (status bar) */
static void WxIcon(GpGraphics *g, int code, BOOL night, float cx, float cy, float s, BOOL dark, ARGB mono) {
    ARGB sun = mono ? mono : ARGBC(255, 255, 196, 0), moon = mono ? mono : dark ? ARGBC(255, 236, 238, 250) : ARGBC(255, 112, 118, 190);
    ARGB cl = mono ? mono : dark ? ARGBC(255, 246, 247, 252) : ARGBC(255, 158, 172, 196);
    ARGB cl2 = mono ? mono : dark ? ARGBC(255, 190, 196, 212) : ARGBC(255, 118, 132, 160);
    ARGB rain = mono ? mono : ARGBC(255, 64, 156, 255), snow = mono ? mono : dark ? ARGBC(255, 190, 228, 255) : ARGBC(255, 80, 170, 230);
    ARGB dust = mono ? mono : ARGBC(255, 196, 160, 104), bolt = mono ? mono : ARGBC(255, 255, 196, 0);
    float lw = s * 0.075f;
    if (code == 0) { if (night) WxMoonIco(g, cx, cy, s * 1.1f, moon); else WxSunIco(g, cx, cy, s, sun); return; }
    if (code == 1) {
        if (night) WxMoonIco(g, cx + s * 0.16f, cy - s * 0.14f, s * 0.78f, moon); else WxSunIco(g, cx + s * 0.16f, cy - s * 0.14f, s * 0.70f, sun);
        WxCloud(g, cx - s * 0.06f, cy + s * 0.07f, s * 0.80f, cl);
        return;
    }
    if (code == 2) { if (!mono) WxCloud(g, cx + s * 0.16f, cy - s * 0.14f, s * 0.66f, cl2); WxCloud(g, cx - s * 0.04f, cy + s * 0.02f, s * 0.90f, cl); return; }
    if (code == 18 || code == 53 || (code >= 20 && code == 20) || code == 29 || code == 30 || code == 31) {
        ARGB c = code == 18 ? cl : dust;
        for (int i = 0; i < 4; i++) {
            float y = cy - s * 0.27f + i * s * 0.18f, in = (i & 1) ? s * 0.10f : 0.f;
            WxSeg(g, c, lw, cx - s * 0.38f + in, y, cx + s * 0.28f + in, y);
        }
        return;
    }
    if (code < 0 || code > 31) { WxCloud(g, cx, cy, s * 0.88f, cl); return; }
    BOOL thunder = code == 4 || code == 5, isSnow = (code >= 13 && code <= 17) || (code >= 26 && code <= 28), sleet = code == 6 || code == 19;
    if (code == 3 || code == 13) { if (night) WxMoonIco(g, cx + s * 0.18f, cy - s * 0.24f, s * 0.62f, moon); else WxSunIco(g, cx + s * 0.18f, cy - s * 0.22f, s * 0.58f, sun); }
    WxCloud(g, cx - s * 0.02f, cy - s * 0.14f, s * 0.82f, cl);
    float y0 = cy + s * 0.22f, y1 = cy + s * 0.40f;
    if (thunder) {
        float xy[12] = { cx + s * 0.02f, cy + s * 0.12f, cx - s * 0.13f, cy + s * 0.32f, cx - s * 0.01f, cy + s * 0.32f,
                         cx - s * 0.07f, cy + s * 0.48f, cx + s * 0.13f, cy + s * 0.25f, cx + s * 0.01f, cy + s * 0.25f };
        WxSeg(g, rain, lw, cx - s * 0.22f, y0, cx - s * 0.28f, y1); WxSeg(g, rain, lw, cx + s * 0.27f, y0, cx + s * 0.21f, y1);
        WxPoly(g, bolt, xy, 6);
        if (code == 5) WxFillE(g, snow, cx + s * 0.36f, y1, s * 0.05f);
        return;
    }
    if (isSnow) {
        int n = (code == 16 || code == 17 || code >= 27) ? 4 : (code == 15 || code == 26) ? 3 : 2;
        for (int i = 0; i < n; i++) {
            float x = cx + (i - (n - 1) * 0.5f) * s * 0.20f, y = (i & 1) ? y1 : y0 + s * 0.04f;
            WxFillE(g, snow, x, y, s * 0.055f);
        }
        return;
    }
    int n = code == 7 || code == 3 ? 2 : code == 8 || code == 21 || sleet ? 3 : 4;
    for (int i = 0; i < n; i++) {
        float x = cx + (i - (n - 1) * 0.5f) * s * 0.19f;
        if (sleet && (i & 1)) WxFillE(g, snow, x - s * 0.03f, (y0 + y1) / 2, s * 0.055f);
        else WxSeg(g, rain, lw, x + s * 0.03f, y0, x - s * 0.05f, y1);
    }
}
static void WxSunsetIco(GpGraphics *g, float cx, float cy, float s, BOOL rising, ARGB c) {
    float lw = s * 0.075f, by = cy + s * 0.22f, R = s * 0.19f, xy[30]; int n = 0;
    for (int i = 0; i <= 12; i++) { float a = (180.f + i * 15.f) * 0.0174533f; xy[n * 2] = cx + R * cosf(a); xy[n * 2 + 1] = by - s * 0.02f + R * sinf(a); n++; }
    WxPoly(g, c, xy, n);
    WxSeg(g, c, lw, cx - s * 0.42f, by + s * 0.10f, cx + s * 0.42f, by + s * 0.10f);
    WxSeg(g, c, lw, cx - s * 0.40f, by - s * 0.02f, cx - s * 0.30f, by - s * 0.02f);
    WxSeg(g, c, lw, cx + s * 0.30f, by - s * 0.02f, cx + s * 0.40f, by - s * 0.02f);
    float t = cy - s * 0.42f, b = cy - s * 0.14f, h = rising ? t : b, k = rising ? s * 0.11f : -s * 0.11f;
    WxSeg(g, c, lw, cx, t, cx, b);
    WxSeg(g, c, lw, cx - s * 0.11f, h + k, cx, h);
    WxSeg(g, c, lw, cx + s * 0.11f, h + k, cx, h);
}

/* ---------- fonts and text ---------- */
static GpFont *g_wxF[10]; static int g_wxFs[10], g_wxNF, g_wxFnext;
static GpFont *WxFont(int px, BOOL bold) {
    if (px < 7) px = 7;
    int key = px * 2 + (bold ? 1 : 0);
    for (int i = 0; i < g_wxNF; i++) if (g_wxFs[i] == key) return g_wxF[i];
    GpFont *f = NULL;
    if (g_fam) GdipCreateFont(g_fam, (REAL)px, bold ? 1 : 0, 2, &f);
    if (!f) return bold ? g_fontBold : g_font;
    int k = g_wxNF < 10 ? g_wxNF++ : (g_wxFnext = (g_wxFnext + 1) % 10);
    if (g_wxF[k]) GdipDeleteFont(g_wxF[k]);
    g_wxF[k] = f; g_wxFs[k] = key;
    return f;
}
static void WxFontsFree(void) { for (int i = 0; i < 10; i++) if (g_wxF[i]) { GdipDeleteFont(g_wxF[i]); g_wxF[i] = NULL; } g_wxNF = 0; }
static void WxTx(GpGraphics *g, const WCHAR *t, float px, BOOL bold, float x, float y, float w, float h, ARGB c, int al) {
    GpFont *f = WxFont((int)px, bold);
    if (al == 0) DrawTextBox(g, t, f, x, y, w, h, c, TRUE);
    else if (al == 1) DrawCentered(g, t, f, x, y, w, h, c);
    else DrawTextBoxR(g, t, f, x, y, w, h, c);
}

/* ---------- faces shared by the desk card and the pop-up ---------- */
static void WxHiLo(int i, WCHAR *hi, WCHAR *lo) {
    lstrcpyW(hi, L"--°"); lstrcpyW(lo, L"--°");
    if (!g_wx.ok || i >= g_wx.nd) return;
    int h = g_wx.day[i].hi, l = g_wx.day[i].lo;
    if (i == 0 && h >= 9000) h = WxNowT();
    if (i == 0 && l >= 9000) l = WxNowT();
    if (h < 9000) wsprintfW(hi, L"%d°", h);
    if (l < 9000) wsprintfW(lo, L"%d°", l);
}
static void WxHourRow(GpGraphics *g, float x, float y, float w, float h, ARGB ink, ARGB sub, BOOL dark) {
    int rise, set; WxSun(&rise, &set);
    int now = WxNowMin(), cols = 6, src = 0, sunDone = 0;
    float cw = w / cols, fs = h * 0.17f;
    int prev = now;
    for (int i = 0; i < cols && src < g_wx.nh; i++) {
        const WxHour *q = &g_wx.hour[src];
        int m = q->hh * 60 + q->mi; if (m < prev - 90) m += 1440;
        float bx = x + i * cw;
        WCHAR t[16], v[12];
        int ev = !sunDone && set > prev && set <= m ? set : !sunDone && rise + 1440 > prev && rise + 1440 <= m ? rise + 1440 : !sunDone && rise > prev && rise <= m ? rise : 0;
        if (ev) {   /* sunrise / sunset sits between the two forecast steps */
            sunDone = 1;
            wsprintfW(t, L"%02d:%02d", (ev / 60) % 24, ev % 60);
            WxTx(g, t, fs, TRUE, bx - 4, y, cw + 8, h * 0.24f, sub, 1);
            WxSunsetIco(g, bx + cw / 2, y + h * 0.51f, h * 0.34f, ev != set, ink);
            WxTx(g, ev == set ? L"日落" : L"日出", fs, TRUE, bx - 4, y + h * 0.74f, cw + 8, h * 0.26f, ink, 1);
            prev = ev; continue;
        }
        wsprintfW(t, L"%d时", q->hh);
        WxTx(g, t, fs, TRUE, bx - 4, y, cw + 8, h * 0.24f, sub, 1);
        WxIcon(g, q->code, WxNight(q->hh * 60), bx + cw / 2, y + h * 0.50f, h * 0.36f, dark, 0);
        WxDeg(q->t, v);
        WxTx(g, v, fs * 1.08f, TRUE, bx - 4, y + h * 0.74f, cw + 8, h * 0.26f, ink, 1);
        prev = m; src++;
    }
    if (!g_wx.nh) WxTx(g, L"逐时预报暂不可用", fs, FALSE, x, y, w, h, sub, 1);
}
static void WxDayRows(GpGraphics *g, float x, float y, float w, float h, ARGB ink, ARGB sub, ARGB line, BOOL dark) {
    static const WCHAR *wd[7] = { L"周日", L"周一", L"周二", L"周三", L"周四", L"周五", L"周六" };
    int n = g_wx.nd - 1; if (n > 5) n = 5;
    if (n < 1) return;
    int mn = 9999, mx = -9999;
    for (int i = 1; i <= n; i++) { if (g_wx.day[i].lo < 9000 && g_wx.day[i].lo < mn) mn = g_wx.day[i].lo; if (g_wx.day[i].hi < 9000 && g_wx.day[i].hi > mx) mx = g_wx.day[i].hi; }
    if (mx <= mn) mx = mn + 1;
    float rh = h / 5, fs = rh * 0.52f;
    for (int i = 1; i <= n; i++) {
        const WxDay *d = &g_wx.day[i];
        float ry = y + (i - 1) * rh;
        static const int tab[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
        int yy = d->y - (d->m < 3), dow = d->m >= 1 && d->m <= 12 ? (yy + yy / 4 - yy / 100 + yy / 400 + tab[d->m - 1] + d->d) % 7 : 0;
        WCHAR hi[12], lo[12]; WxHiLo(i, hi, lo);
        WCHAR dl[16]; wsprintfW(dl, L"%s %d", wd[dow < 0 ? 0 : dow], d->d);   /* weekday + day of month */
        WxTx(g, dl, fs * 0.88f, TRUE, x, ry, w * 0.19f, rh, ink, 0);
        WxIcon(g, d->dc > 60 ? d->nc : d->dc, FALSE, x + w * 0.25f, ry + rh / 2, rh * 0.82f, dark, 0);
        WxTx(g, lo, fs, TRUE, x + w * 0.31f, ry, w * 0.12f, rh, sub, 2);
        float bx = x + w * 0.46f, bw = w * 0.39f, bh = rh * 0.16f, by = ry + (rh - bh) / 2;
        FillRR(g, line, bx, by, bw, bh, bh / 2);
        if (d->lo < 9000 && d->hi < 9000) {
            float a = (float)(d->lo - mn) / (mx - mn), b = (float)(d->hi - mn) / (mx - mn);
            float fw = (b - a) * bw; if (fw < bh) fw = bh;
            float fx = bx + a * bw; if (fx + fw > bx + bw) fx = bx + bw - fw;
            FillRR(g, d->hi >= 28 ? ARGBC(255, 255, 159, 10) : d->hi <= 8 ? ARGBC(255, 100, 190, 255) : ARGBC(255, 120, 200, 120), fx, by, fw, bh, bh / 2);
        }
        WxTx(g, hi, fs, TRUE, x + w * 0.86f, ry, w * 0.14f, rh, ink, 2);
    }
}
/* variant: 0 = 2x1, 1 = 2x2, 2 = 4x2, 3 = 4x4 (also the pop-up) */
static void WxFace(GpGraphics *g, int variant, float x, float y, float w, float h, ARGB ink, ARGB sub, ARGB line, BOOL dark) {
    WxEnsure();
    if (!g_wx.ok) {
        float s = h < w ? h : w;
        WxCloud(g, x + w / 2, y + h * 0.36f, s * 0.30f, sub);
        WxTx(g, WxStatus(), s * 0.10f < 11 ? 11 : s * 0.10f, FALSE, x, y + h * 0.56f, w, h * 0.2f, sub, 1);
        return;
    }
    WCHAR t[12], hi[12], lo[12], hl[48];
    WxTempText(t); WxHiLo(0, hi, lo);
    wsprintfW(hl, L"最高%s 最低%s", hi, lo);
    int code = WxNowCode(); BOOL night = WxNight(WxNowMin());
    if (variant == 0) {
        float p = h * 0.13f;
        WxTx(g, t, h * 0.46f, FALSE, x + p, y, w * 0.48f, h, ink, 0);
        WxIcon(g, code, night, x + w * 0.76f, y + h * 0.33f, h * 0.44f, dark, 0);
        wsprintfW(hl, L"%s %s", g_wx.city, WxName(code));
        WxTx(g, hl, h * 0.17f, TRUE, x + w * 0.52f, y + h * 0.62f, w * 0.48f - p / 2, h * 0.26f, sub, 1);
        return;
    }
    if (variant == 1) {
        float p = h * 0.10f, iw = w - 2 * p;
        WxTx(g, g_wx.city, h * 0.11f, TRUE, x + p, y + p * 0.7f, iw, h * 0.14f, ink, 0);
        WxTx(g, t, h * 0.30f, FALSE, x + p - 2, y + h * 0.20f, iw, h * 0.34f, ink, 0);
        WxIcon(g, code, night, x + p + h * 0.07f, y + h * 0.63f, h * 0.15f, dark, 0);
        WxTx(g, WxName(code), h * 0.10f, TRUE, x + p, y + h * 0.70f, iw, h * 0.11f, ink, 0);
        WxTx(g, hl, h * 0.10f, TRUE, x + p, y + h * 0.82f, iw, h * 0.12f, sub, 0);
        return;
    }
    float p = w * 0.05f, iw = w - 2 * p;
    float head = variant == 2 ? h * 0.50f : h * 0.245f;
    WxTx(g, g_wx.city, head * 0.19f, TRUE, x + p, y + head * 0.10f, iw * 0.5f, head * 0.24f, ink, 0);
    WxTx(g, t, head * 0.48f, FALSE, x + p - 3, y + head * 0.36f, iw * 0.45f, head * 0.56f, ink, 0);
    WxIcon(g, code, night, x + w - p - head * 0.13f, y + head * 0.22f, head * 0.28f, dark, 0);
    WxTx(g, WxName(code), head * 0.16f, TRUE, x + w * 0.45f, y + head * 0.40f, w * 0.55f - p, head * 0.22f, ink, 2);
    WxTx(g, hl, head * 0.16f, TRUE, x + w * 0.35f, y + head * 0.66f, w * 0.65f - p, head * 0.22f, sub, 2);
    if (variant == 2) { WxHourRow(g, x + p, y + h * 0.52f, iw, h * 0.43f, ink, sub, dark); return; }
    FillRR(g, line, x + p, y + h * 0.265f, iw, 1.f, 0.f);
    WxHourRow(g, x + p, y + h * 0.29f, iw, h * 0.215f, ink, sub, dark);
    FillRR(g, line, x + p, y + h * 0.53f, iw, 1.f, 0.f);
    WxDayRows(g, x + p, y + h * 0.55f, iw, h * 0.42f, ink, sub, line, dark);
}

/* ---------- dock widget ---------- */
static void DrawWxWidget(GpGraphics *g, float x, float y, float w, float h) {
    WxEnsure();
    ARGB c = WFg(g_dark ? ARGBC(235, 245, 245, 250) : ARGBC(232, 30, 32, 40));
    WCHAR t[12]; WxTempText(t);
    int code = WxNowCode(); BOOL night = WxNight(WxNowMin());
    float m = h < w ? h : w;
    if (w > h * 1.25f) {   /* double width: icon | temperature over city */
        WxIcon(g, code, night, x + h * 0.46f, y + h / 2, h * 0.62f, g_dark, 0);
        WxTx(g, t, h * 0.32f, TRUE, x + h * 0.82f, y + h * 0.12f, w - h * 0.86f, h * 0.42f, c, 0);
        WxTx(g, g_wx.ok ? g_wx.city : L"天气", h * 0.20f, FALSE, x + h * 0.82f, y + h * 0.54f, w - h * 0.86f, h * 0.30f, c, 0);
        return;
    }
    WxIcon(g, code, night, x + w / 2, y + h * 0.37f, m * 0.56f, g_dark, 0);
    WxTx(g, t, m * 0.25f, TRUE, x - 4, y + h * 0.62f, w + 8, h * 0.32f, c, 1);
}

/* ---------- pop-up ---------- */
/* extra cities shown as tabs above the forecast: ini [Weather] Cities = a|b|c (the main city is always the first tab) */
static BOOL TbPickColor(int *io);   /* minidock.c */
#define WX_TABS 6
static int g_wxTabCol[WX_TABS + 1] = { -1, -1, -1, -1, -1, -1, -1 };   /* COLORREF per tab, -1 = automatic */
static WCHAR g_wxTabC[WX_TABS][40]; static int g_wxNTab, g_wxTabSel; static BOOL g_wxTabLoaded;
static void WxTabsLoad(void) {
    if (g_wxTabLoaded) return; g_wxTabLoaded = TRUE;
    for (int i = 0; i <= WX_TABS; i++) { WCHAR k[16]; wsprintfW(k, L"TabCol%d", i); g_wxTabCol[i] = (int)GetPrivateProfileIntW(L"WxTabs", k, -1, g_ini); }
    WCHAR b[300]; GetPrivateProfileStringW(L"WxTabs", L"Cities", L"", b, 300, g_ini);
    WCHAR *p = b; g_wxNTab = 0;
    while (*p && g_wxNTab < WX_TABS) { WCHAR *q = p; while (*q && *q != L'|') q++; int n = (int)(q - p); if (n > 0 && n < 40) { lstrcpynW(g_wxTabC[g_wxNTab], p, n + 1); g_wxNTab++; } p = *q ? q + 1 : q; }
}
static void WxTabsSave(void) {
    WCHAR b[300] = L""; for (int i = 0; i < g_wxNTab; i++) { if (i) lstrcatW(b, L"|"); lstrcatW(b, g_wxTabC[i]); }
    WritePrivateProfileStringW(L"WxTabs", L"Cities", b[0] ? b : NULL, g_ini);
    for (int i = 0; i <= WX_TABS; i++) { WCHAR k[16], v[16]; wsprintfW(k, L"TabCol%d", i); wsprintfW(v, L"%d", g_wxTabCol[i]); WritePrivateProfileStringW(L"WxTabs", k, g_wxTabCol[i] >= 0 ? v : NULL, g_ini); }
}
typedef struct { RECT city, ref, add, rm, tab[WX_TABS + 1]; int hover, act, ntab, drag; } WxPop;
static void WxPopDraw(PopCtx *c, GpGraphics *g) {
    WxPop *u = (WxPop *)c->u;
    ARGB ink = g_dark ? ARGBC(255, 244, 244, 248) : ARGBC(255, 26, 28, 36), sub = g_dark ? ARGBC(185, 232, 234, 244) : ARGBC(180, 40, 44, 56);
    ARGB line = g_dark ? ARGBC(48, 255, 255, 255) : ARGBC(40, 0, 0, 0);
    float W = (float)(c->W - 2 * PM), H = (float)(c->H - 2 * PM), fh = (float)Sc(40);
    WxTabsLoad(); u->ntab = g_wxNTab + 1; SetRectEmpty(&u->rm);
    float ty = (float)Sc(32), th = (float)Sc(26);
    if (g_wxNTab == 0) ty = 0;
    else {   /* tab row: main city + added cities */
        static const ARGB pal[7] = { 0xFF2E86FF, 0xFF2FB36B, 0xFFE8963C, 0xFFB45CE0, 0xFFE0536B, 0xFF21B5C9, 0xFF8A8F99 };
        if (g_wxTabSel > g_wxNTab) g_wxTabSel = 0;
        float tw = W / u->ntab - Sc(6); if (tw > Sc(84)) tw = (float)Sc(84);
        for (int i = 0; i < u->ntab; i++) {
            float tx = PM + Sc(8) + i * (tw + Sc(6));
            SetRect(&u->tab[i], (int)tx, PM + Sc(4), (int)(tx + tw), PM + Sc(4) + (int)th);
            BOOL on = i == g_wxTabSel;
            FillRR(g, on ? (g_wxTabCol[i] >= 0 ? ARGBC(255, GetRValue(g_wxTabCol[i]), GetGValue(g_wxTabCol[i]), GetBValue(g_wxTabCol[i])) : pal[i % 7]) : (g_dark ? ARGBC(32, 255, 255, 255) : ARGBC(16, 0, 0, 0)), tx, (float)(PM + Sc(4)), tw, th, th / 2);
            const WCHAR *nm = i == 0 ? (g_wxs[0].city[0] ? g_wxs[0].city : L"当前") : g_wxTabC[i - 1];
            WxTx(g, nm, (float)Sc(12), on, tx, (float)(PM + Sc(4)), tw - (on && i ? Sc(14) : 0), th, on ? ARGBC(255, 255, 255, 255) : ink, 1);
            if (on && i) { SetRect(&u->rm, (int)(tx + tw - Sc(18)), PM + Sc(4), (int)(tx + tw), PM + Sc(4) + (int)th); WxTx(g, L"×", (float)Sc(13), TRUE, (float)u->rm.left, (float)u->rm.top, (float)Sc(18), th, ARGBC(255, 255, 255, 255), 1); }
        }
    }
    if (g_wxNTab) { WxSlotPush(g_wxTabSel ? g_wxTabC[g_wxTabSel - 1] : L""); WxEnsure(); }
    WxFace(g, 3, PM, PM + Sc(4) + ty, W, H - fh - Sc(4) - ty, ink, sub, line, g_dark);
    float y = PM + H - fh, bw = (float)Sc(64), bh = (float)Sc(28);
    WCHAR f[64];
    if (g_wx.ok) wsprintfW(f, L"中国气象局 · %s 更新", g_wx.updated); else lstrcpyW(f, L"中国气象局");
    WxTx(g, f, (float)Sc(11), FALSE, PM + Sc(16), y, W - bw * 3 - Sc(40), bh, sub, 0);
    RECT *r[3] = { &u->city, &u->ref, &u->add };
    static const WCHAR *lb[3] = { L"城市…", L"刷新", L"＋添加" };
    for (int i = 0; i < 3; i++) {
        float bx = PM + W - Sc(12) - (3 - i) * bw - (2 - i) * Sc(6);
        r[i]->left = (int)bx; r[i]->top = (int)y; r[i]->right = (int)(bx + bw); r[i]->bottom = (int)(y + bh);
        FillRR(g, u->hover == i + 1 ? (g_dark ? ARGBC(70, 255, 255, 255) : ARGBC(36, 0, 0, 0)) : (g_dark ? ARGBC(32, 255, 255, 255) : ARGBC(16, 0, 0, 0)), bx, y, bw, bh, bh / 2);
        WxTx(g, lb[i], (float)Sc(12), FALSE, bx, y, bw, bh, ink, 1);
    }
    WxSlotPop();
}
static int WxPopHit(WxPop *u, int x, int y) {
    POINT p = { x, y };
    if (PtInRect(&u->rm, p)) return 4;
    for (int i = 0; i < u->ntab; i++) if (PtInRect(&u->tab[i], p)) return 10 + i;
    return PtInRect(&u->city, p) ? 1 : PtInRect(&u->ref, p) ? 2 : PtInRect(&u->add, p) ? 3 : 0;
}
static void WxTabSwap(int a, int b) {   /* tab indexes >= 1: swap city and colour */
    WCHAR t[40]; lstrcpyW(t, g_wxTabC[a - 1]); lstrcpyW(g_wxTabC[a - 1], g_wxTabC[b - 1]); lstrcpyW(g_wxTabC[b - 1], t);
    int k = g_wxTabCol[a]; g_wxTabCol[a] = g_wxTabCol[b]; g_wxTabCol[b] = k;
}
static void WxPopMove(PopCtx *c, int x, int y) {
    WxPop *u = (WxPop *)c->u; u->hover = WxPopHit(u, x, y);
    if (u->drag >= 1 && u->hover >= 11 && u->hover - 10 != u->drag) {   /* drag a tab over another one to reorder */
        int j = u->hover - 10; WxTabSwap(u->drag, j);
        if (g_wxTabSel == u->drag) g_wxTabSel = j; else if (g_wxTabSel == j) g_wxTabSel = u->drag;
        u->drag = j; WxTabsSave();
    }
}
static void WxPopDn(PopCtx *c, int x, int y) { WxPop *u = (WxPop *)c->u; int h = WxPopHit(u, x, y); if (h >= 10) { g_wxTabSel = h - 10; u->drag = h - 10; } }
static void WxPopRup(PopCtx *c, int x, int y) {   /* right-click a tab: pick its colour */
    WxPop *u = (WxPop *)c->u; int h = WxPopHit(u, x, y);
    if (h >= 10) { int i = h - 10, col = g_wxTabCol[i] >= 0 ? g_wxTabCol[i] : RGB(0x2E, 0x86, 0xFF); if (TbPickColor(&col)) { g_wxTabCol[i] = col; WxTabsSave(); } }
}
static void WxPopUp(PopCtx *c, int x, int y) {
    WxPop *u = (WxPop *)c->u; int h = WxPopHit(u, x, y); u->drag = 0;
    if (h == 1) { u->act = 1; c->done = 1; }
    else if (h == 2) WxRefreshNow();
    else if (h == 3) { u->act = 2; c->done = 1; }
    else if (h == 4 && g_wxTabSel > 0) {
        for (int i = g_wxTabSel - 1; i < g_wxNTab - 1; i++) { lstrcpyW(g_wxTabC[i], g_wxTabC[i + 1]); g_wxTabCol[i + 1] = g_wxTabCol[i + 2]; }
        g_wxTabCol[g_wxNTab] = -1;
        g_wxNTab--; g_wxTabSel = 0; WxTabsSave();
    } else if (h >= 10) g_wxTabSel = h - 10;
}
static void ShowWxPopup(void) {
    if (GetTickCount() - g_popupClosedTick < 350) return;
    WxPop *u = (WxPop *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WxPop));
    PopCtx *c = (PopCtx *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(PopCtx));
    if (!u || !c) { if (u) HeapFree(GetProcessHeap(), 0, u); if (c) HeapFree(GetProcessHeap(), 0, c); return; }
    g_wxPopOpen++;
    WxEnsure();
    c->u = u; c->draw = WxPopDraw; c->mv = WxPopMove; c->dn = WxPopDn; c->up = WxPopUp; c->rup = WxPopRup; c->live = TRUE; c->liveInterval = 1000;
    PopRun(&g_wScr[W_WEATHER], Sc(360), Sc(420), c);
    g_wxPopOpen--;
    int act = u->act;
    HeapFree(GetProcessHeap(), 0, c); HeapFree(GetProcessHeap(), 0, u);
    if (act == 1) WxAskCity();
    else if (act == 2 && g_wxNTab < WX_TABS) {   /* add a city as a new tab */
        WCHAR nc[40] = L"";
        if (WxPickCity(nc, 40, TRUE) && nc[0]) { lstrcpynW(g_wxTabC[g_wxNTab], nc, 40); g_wxTabSel = ++g_wxNTab; WxTabsSave(); WxSlotFor(nc); }
    }
}
