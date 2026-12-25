/* ======================= settings UI of the widget library (cards) and of the desktop cards page =======================
   Included once by minidock.c right before PaintRow (needs the settings colours / row types).  Row type R_WTILES draws a grid of tiles:
   act 0..4 = widget library group, act 100 = "add a desktop card" chips. */
typedef struct { const WCHAR *name, *desc; int glyph; int *dock; int link; int card; } DcTile;
static const DcTile g_dcT0[] = {
    { L"通知", L"应用的任务栏闪烁 / 未读提醒", 0, &cfg.notifyW, 0, -1 },
    { L"控制中心", L"WiFi、蓝牙、音量、深色模式等", 1, &cfg.ctrlCenter, 36, -1 },
    { L"资源监视器", L"CPU / 内存 / 磁盘 / 温度占用，点击进入详细设置", 2, &cfg.resMon, 49, DK_RES },
    { L"网速", L"实时上传 / 下载速度与流量", 3, &cfg.netW, 44, DK_NET },
    { L"电池健康", L"实时电量与健康度", 4, &cfg.battW, 0, DK_BATT },
    { L"隐私指示", L"定位 / 摄像头 / 麦克风使用提示", 5, &cfg.privW, 0, -1 } };
static const DcTile g_dcT1[] = {
    { L"时间与日期", L"Dock 右侧的时钟，点开是日历", 7, &cfg.clock, 24, DK_CLOCK },
    { L"输入法", L"当前输入法，点击切换", 6, &cfg.imeW, 0, -1 },
    { L"天气", L"中国气象局数据；Dock / 状态栏 / 桌面卡片", 23, &cfg.wxW, 0, DK_WEATHER } };
static const DcTile g_dcT2[] = {
    { L"系统托盘", L"托盘图标面板", 10, &cfg.trayW, 37, -1 },
    { L"布局切换", L"一键切换整套 Dock / 状态栏布局", 11, &cfg.modeW, 0, -1 },
    { L"专注模式", L"勿扰：屏蔽通知横幅，可定时恢复", 5, &cfg.focusW, 0, -1 },
    { L"电源", L"关机 / 重启 / 睡眠 / 锁屏", 12, &cfg.powerW, 0, DK_POWER },
    { L"返回桌面", L"最小化所有窗口，再点恢复", 13, &cfg.deskW, 0, DK_DESK },
    { L"隐藏桌面图标", L"隐藏 / 显示桌面上的图标", 14, &cfg.hicW, 0, DK_HIC } };
static const DcTile g_dcT3[] = {
    { L"课程表", L"今日课程与一周课表", 15, &cfg.ttW, 45, DK_TT },
    { L"速记", L"富文本速记，可导出 txt", 16, &cfg.notes, 26, DK_NOTE },
    { L"计时器 / 待办", L"倒计时、秒表与待办清单", 17, &cfg.toolW, 0, DK_TODO },
    { L"媒体控制", L"封面、播放 / 暂停、上下首、音量与进度", 19, &cfg.mediaW, 48, DK_MEDIA } };
static const DcTile g_dcT5[] = {   /* cards that exist only on the desktop (no dock widget, no status-bar item) */
    { L"日历", L"月历、农历、日程", 8, NULL, 0, DK_CAL },
    { L"照片墙", L"照片 / 文件夹 / 网络图片轮播，可添加多张", 20, NULL, 0, DK_PHOTO },
    { L"已连接的设备", L"蓝牙耳机、键盘、鼠标、音响、手柄的电量", 21, NULL, 0, DK_DEV },
    { L"桌面盒子", L"把桌面图标收进盒子：标签页、加密、自动整理、拖入拖出", 22, NULL, 0, DK_BOX } };
static const DcTile g_dcT4[] = { { L"自定义小组件", L"链接 / 文件 / 设置页 / 命令；可在桌面卡片里成组摆放", 18, NULL, 42, DK_CUST } };
static int DcGroup(int grp, const DcTile **t) {
    switch (grp) {
    case 0: *t = g_dcT0; return 6;
    case 1: *t = g_dcT1; return 3;
    case 5: *t = g_dcT5; return 4;
    case 2: *t = g_dcT2; return 6;
    case 3: *t = g_dcT3; return 4;
    default: *t = g_dcT4; return 1;
    }
}
static const ARGB g_dcGlyCol[24] = { 0xFFFF9F0A, 0xFF8E8E93, 0xFF0A84FF, 0xFF30B0C7, 0xFF30D158, 0xFFBF5AF2, 0xFF5E5CE6, 0xFFFF9F0A, 0xFFFF453A, 0xFF5E5CE6,
    0xFF8E8E93, 0xFF5E5CE6, 0xFFFF453A, 0xFF0A84FF, 0xFF64D2FF, 0xFF30B0C7, 0xFFFFCC00, 0xFFFF9F0A, 0xFF8E8E93, 0xFF0A84FF, 0xFFFF6482, 0xFF0A84FF, 0xFFFF9F0A, 0xFF32ADE6 };
static void DcGlyph(GpGraphics *g, int id, float x, float y, float s) {   /* white glyph on a coloured rounded square */
    ARGB col = g_dcGlyCol[id < 0 || id > 23 ? 0 : id], w = ARGBC(255, 255, 255, 255);
    FillRR(g, col, x, y, s, s, s * 0.26f);
    float cx = x + s / 2, cy = y + s / 2, u = s / 24.f, lw = 1.9f * u;
    {   /* v2.9.3: the glyphs that have a counterpart in the shared icon set use it (same drawing as the settings sidebar and the menus) */
        static const signed char ic[23] = { IC_BELL, IC_GEN, IC_GAUGE, -1, -1, -1, -1, IC_CLOCK, -1, -1, -1, -1, IC_POWER, -1, -1, -1, IC_NOTE, IC_CHECK, -1, -1, -1, -1, -1 };
        int k = (id < 0 || id > 22) ? -1 : ic[id];
        if (id == 23) { WxIcon(g, 1, FALSE, cx, cy, s * 0.78f, TRUE, 0); return; }
        if (k >= 0) { float gs = s * 0.64f; IcoDraw(g, k, cx - gs / 2, cy - gs / 2, gs, w); return; }
    }
    GpPen *p = NULL; GdipCreatePen1(w, lw < 1.4f ? 1.4f : lw, 2, &p); if (!p) return;
    GdipSetPenStartCap(p, 2); GdipSetPenEndCap(p, 2);
    switch (id) {
    case 0: GdipDrawArc(g, p, cx - 6 * u, cy - 7 * u, 12 * u, 12 * u, 180, 180); GdipDrawLine(g, p, cx - 6 * u, cy - 1 * u, cx - 6 * u, cy + 4 * u); GdipDrawLine(g, p, cx + 6 * u, cy - 1 * u, cx + 6 * u, cy + 4 * u); GdipDrawLine(g, p, cx - 7 * u, cy + 4 * u, cx + 7 * u, cy + 4 * u); break;
    case 1: for (int i = 0; i < 3; i++) { float yy = cy + (i - 1) * 6 * u; GdipDrawLine(g, p, cx - 7 * u, yy, cx + 7 * u, yy); FillRR(g, w, cx + (i - 1) * 3 * u - 1.8f * u, yy - 1.8f * u, 3.6f * u, 3.6f * u, 1.8f * u); } break;
    case 2: for (int i = 0; i < 3; i++) GdipDrawLine(g, p, cx + (i - 1) * 5.5f * u, cy + 7 * u, cx + (i - 1) * 5.5f * u, cy + (4 - i * 4) * u - 3 * u); break;
    case 3: GdipDrawLine(g, p, cx - 3 * u, cy + 6 * u, cx - 3 * u, cy - 6 * u); GdipDrawLine(g, p, cx - 6 * u, cy - 3 * u, cx - 3 * u, cy - 6 * u); GdipDrawLine(g, p, cx + 3 * u, cy - 6 * u, cx + 3 * u, cy + 6 * u); GdipDrawLine(g, p, cx + 6 * u, cy + 3 * u, cx + 3 * u, cy + 6 * u); break;
    case 4: StrokeRR(g, w, lw, cx - 8 * u, cy - 4 * u, 14 * u, 8 * u, 2 * u); FillRR(g, w, cx - 6 * u, cy - 2 * u, 7 * u, 4 * u, 1 * u); FillRR(g, w, cx + 6.5f * u, cy - 1.5f * u, 1.8f * u, 3 * u, 0.8f * u); break;
    case 5: GdipDrawEllipse(g, p, cx - 6 * u, cy - 6 * u, 12 * u, 12 * u); FillRR(g, w, cx - 2.2f * u, cy - 2.2f * u, 4.4f * u, 4.4f * u, 2.2f * u); break;
    case 6: DrawCentered(g, L"中", g_fontBold, x, y, s, s, w); break;
    case 7: GdipDrawEllipse(g, p, cx - 7.5f * u, cy - 7.5f * u, 15 * u, 15 * u); GdipDrawLine(g, p, cx, cy, cx, cy - 5 * u); GdipDrawLine(g, p, cx, cy, cx + 3.5f * u, cy + 2 * u); break;
    case 8: StrokeRR(g, w, lw, cx - 7.5f * u, cy - 6.5f * u, 15 * u, 14 * u, 2.5f * u); GdipDrawLine(g, p, cx - 7.5f * u, cy - 2 * u, cx + 7.5f * u, cy - 2 * u); break;
    case 10: GdipDrawLine(g, p, cx - 5 * u, cy + 2 * u, cx, cy - 3 * u); GdipDrawLine(g, p, cx, cy - 3 * u, cx + 5 * u, cy + 2 * u); break;
    case 11: GdipDrawArc(g, p, cx - 6 * u, cy - 6 * u, 12 * u, 12 * u, 40, 280); break;
    case 12: DrawPowerActionGlyph(g, cx - 6 * u, cy - 6 * u, 12 * u, 0, w); break;
    case 13: StrokeRR(g, w, lw, cx - 8 * u, cy - 6 * u, 16 * u, 11 * u, 2 * u); GdipDrawLine(g, p, cx - 3 * u, cy + 8 * u, cx + 3 * u, cy + 8 * u); break;
    case 14: MIcoHic(g, cx, cy, 15 * u, w); break;
    case 19: MIcoMedia(g, cx, cy, 15 * u, w); break;
    case 20: StrokeRR(g, w, lw, cx - 8 * u, cy - 6.5f * u, 16 * u, 13 * u, 2 * u); GdipDrawLine(g, p, cx - 8 * u, cy + 3 * u, cx - 3 * u, cy - 1.5f * u); GdipDrawLine(g, p, cx - 3 * u, cy - 1.5f * u, cx + 1 * u, cy + 2 * u); GdipDrawLine(g, p, cx + 1 * u, cy + 2 * u, cx + 4 * u, cy - 0.5f * u); GdipDrawLine(g, p, cx + 4 * u, cy - 0.5f * u, cx + 8 * u, cy + 3 * u); FillRR(g, w, cx + 3 * u, cy - 4.5f * u, 2.6f * u, 2.6f * u, 1.3f * u); break;
    case 22: StrokeRR(g, w, lw, cx - 8 * u, cy - 5 * u, 16 * u, 12 * u, 2 * u); GdipDrawLine(g, p, cx - 8 * u, cy - 1.5f * u, cx + 8 * u, cy - 1.5f * u); FillRR(g, w, cx - 5 * u, cy + 1.5f * u, 3 * u, 3 * u, 0.8f * u); FillRR(g, w, cx - 1.5f * u, cy + 1.5f * u, 3 * u, 3 * u, 0.8f * u); FillRR(g, w, cx + 2 * u, cy + 1.5f * u, 3 * u, 3 * u, 0.8f * u); break;
    case 21: GdipDrawLine(g, p, cx - 3.5f * u, cy - 4.5f * u, cx + 3.5f * u, cy + 2 * u); GdipDrawLine(g, p, cx + 3.5f * u, cy + 2 * u, cx, cy + 6 * u); GdipDrawLine(g, p, cx, cy + 6 * u, cx, cy - 7 * u); GdipDrawLine(g, p, cx, cy - 7 * u, cx + 3.5f * u, cy - 3.5f * u); GdipDrawLine(g, p, cx + 3.5f * u, cy - 3.5f * u, cx - 3.5f * u, cy + 4.5f * u); break;
    case 15: StrokeRR(g, w, lw, cx - 7.5f * u, cy - 7 * u, 15 * u, 14 * u, 2 * u); GdipDrawLine(g, p, cx - 7.5f * u, cy - 2 * u, cx + 7.5f * u, cy - 2 * u); GdipDrawLine(g, p, cx - 2 * u, cy - 2 * u, cx - 2 * u, cy + 7 * u); break;
    case 16: for (int i = 0; i < 3; i++) GdipDrawLine(g, p, cx - 6 * u, cy + (i - 1) * 5 * u, cx + (i == 2 ? 1 : 6) * u, cy + (i - 1) * 5 * u); break;
    case 17: for (int i = 0; i < 2; i++) { float yy = cy + (i ? 4.5f : -4.5f) * u; GdipDrawLine(g, p, cx - 6 * u, yy, cx - 4.5f * u, yy + 1.5f * u); GdipDrawLine(g, p, cx - 4.5f * u, yy + 1.5f * u, cx - 2 * u, yy - 1.5f * u); GdipDrawLine(g, p, cx, yy, cx + 7 * u, yy); } break;
    default: GdipDrawLine(g, p, cx - 6 * u, cy, cx + 6 * u, cy); GdipDrawLine(g, p, cx, cy - 6 * u, cx, cy + 6 * u); break;
    }
    GdipDeletePen(p);
}
static void DcMiniSw(GpGraphics *g, float x, float y, BOOL on, float a) {
    float w = (float)Sc(34), h = (float)Sc(18), k = (float)Sc(10); ARGB acc = UiAccent();
    FillRR(g, WithA(on ? acc : CtrlFill(), a), x, y, w, h, h / 2);
    StrokeRR(g, WithA(on ? acc : cTrack, a), 1.f, x, y, w, h, h / 2);
    FillRR(g, WithA(on ? UiOnAccent() : cSub, a), x + (on ? w - k - Sc(4) : (float)Sc(4)), y + (h - k) / 2, k, k, k / 2);
}
static BOOL DcChips(const Row *r) { return r->act == 100; }
static int DcCols(const Row *r) { return DcChips(r)?(g_cwW<Sc(500)?2:3):(g_cwW<Sc(470)?1:2); }
static float DcTileH(const Row *r) { return (float)Sc(DcChips(r) ? 44 : 96); }
static int DcTileN(const Row *r) { const DcTile *t; return DcChips(r) ? DK_N : DcGroup(r->act, &t); }
static void DcTileRect(const Row *r, int i, RectF *o) {
    float gp = (float)Sc(10); int cols = DcCols(r);
    o->Width = (g_cwW - gp * (cols + 1)) / cols; o->Height = DcTileH(r);
    o->X = g_x0 + gp + (i % cols) * (o->Width + gp); o->Y = r->y + gp + (i / cols) * (o->Height + gp);
    if (!DcChips(r) && DcTileN(r) == 1) o->Width = g_cwW - gp * 2;   /* v2.9.6: a group with one tile (custom widgets) spans the whole row */
}
static int DcRowH96(int n, int cols, int th) { return ((n + cols - 1) / cols) * (th + 10) + 10; }
static void DcSwRects(const RectF *t, RectF *dock, RectF *card) {   /* hit areas of the two switches inside a library tile */
    dock->X = t->X + Sc(10); dock->Y = t->Y + t->Height - Sc(34); dock->Width = t->Width * 0.5f - Sc(12); dock->Height = (float)Sc(28);
    card->X = t->X + t->Width * 0.5f; card->Y = dock->Y; card->Width = t->Width * 0.5f - Sc(8); card->Height = dock->Height;
}
static const WCHAR *g_dcCatNames[6]={L"系统状态",L"输入、时间与天气",L"系统工具",L"效率工具",L"自定义",L"仅桌面卡片"};
static const int g_dcCatIcons[6]={IC_GAUGE,IC_CLOCK,IC_GEAR,IC_NOTE,IC_SHAPES,IC_WIDGET};
static const ARGB g_dcCatColors[6]={0xFF0A84FF,0xFF12A4B8,0xFF9B59F0,0xFFFF8A1F,0xFF30B25A,0xFFE5484D};
static float DcCatRect(const Row *r,int index,RectF *out) {
    float gap=Sc(7),left=g_x0+Sc(10),x=left,y=r->y+gap,limit=g_x0+g_cwW-Sc(10),h=Sc(32);
    for(int i=0;i<6;i++){
        float w=Sc(44+15*lstrlenW(g_dcCatNames[i]));
        if(w>limit-left)w=limit-left;
        if(x>left && x+w>limit){x=left;y+=h+gap;}
        if(i==index && out){out->X=x;out->Y=y;out->Width=w;out->Height=h;}
        x+=w+gap;
    }
    return y-r->y+h+gap;
}
static float DcDynamicRowH(const Row *r) {
    if(r->act==200)return DcCatRect(r,-1,NULL);
    int n=DcTileN(r),cols=DcCols(r);return ((n+cols-1)/cols)*(DcTileH(r)+Sc(10))+Sc(10);
}
static int DcTileHit(const Row *r, float x, float y) {
    if(r->act==200){for(int i=0;i<6;i++){RectF t;DcCatRect(r,i,&t);if(InRect(&t,x,y))return i+1;}return 0;}
    int n = DcTileN(r);
    for (int i = 0; i < n; i++) {
        RectF t; DcTileRect(r, i, &t);
        if (!InRect(&t, x, y)) continue;
        if (DcChips(r)) return 1 + i * 3 + 1;
        RectF d, c; DcSwRects(&t, &d, &c);
        if (InRect(&d, x, y)) return 1 + i * 3;
        if (InRect(&c, x, y)) return 1 + i * 3 + 1;
        return 1 + i * 3 + 2;
    }
    return 0;
}
static void DrawWTiles(GpGraphics *g, const Row *r, BOOL rowHot) {
    if(r->act==200){
        for(int i=0;i<6;i++){
            RectF t;DcCatRect(r,i,&t);BOOL on=g_dcCategory==i;
            FillRR(g,on?UiAccent():CtrlFill(),t.X,t.Y,t.Width,t.Height,Sc(9));
            if(!on)StrokeRR(g,cLine,1,t.X,t.Y,t.Width,t.Height,Sc(9));
            IcoDraw(g,g_dcCatIcons[i],t.X+Sc(9),t.Y+Sc(7),Sc(18),on?UiOnAccent():g_dcCatColors[i]);
            DrawTextBox(g,g_dcCatNames[i],g_font,t.X+Sc(33),t.Y,t.Width-Sc(37),t.Height,on?UiOnAccent():cText,TRUE);
        }return;
    }
    const DcTile *tl = NULL; int n = DcTileN(r); if (!DcChips(r)) DcGroup(r->act, &tl);
    for (int i = 0; i < n; i++) {
        RectF t; DcTileRect(r, i, &t);
        int pt = rowHot ? g_hotPart : 0, hot = pt >= 1 && (pt - 1) / 3 == i;
        FillRR(g, hot ? cHover : WithA(cHover, 0.45f), t.X, t.Y, t.Width, t.Height, (float)Sc(16));   /* v3.3.1: rounder library tiles, closer to the store-card look */
        StrokeRR(g, cLine, 1.f, t.X, t.Y, t.Width, t.Height, (float)Sc(16));
        if (DcChips(r)) {
            BOOL has = DcHas(i);
            DcGlyph(g, i == DK_CLOCK ? 7 : i == DK_CAL ? 8 : i == DK_RES ? 2 : i == DK_NET ? 3 : i == DK_BATT ? 4 : i == DK_POWER ? 12 : i == DK_DESK ? 13 : i == DK_HIC ? 14 : i == DK_TT ? 15 : i == DK_NOTE ? 16 : i == DK_MEDIA ? 19 : i == DK_PHOTO ? 20 : i == DK_DEV ? 21 : i == DK_CUST ? 18 : i == DK_BOX ? 22 : i == DK_WEATHER ? 23 : 17, t.X + Sc(10), t.Y + (t.Height - Sc(26)) / 2, (float)Sc(26));
            DrawTextBox(g, g_dcKName[i], g_font, t.X + Sc(44), t.Y, t.Width - Sc(44) - Sc(44), t.Height, cText, TRUE);
            DcMiniSw(g, t.X + t.Width - Sc(44), t.Y + (t.Height - Sc(18)) / 2, has, 1.f);
            continue;
        }
        const DcTile *c = &tl[i];
        DcGlyph(g, c->glyph, t.X + Sc(12), t.Y + Sc(10), (float)Sc(34));
        float tw = t.Width - Sc(64) - (c->link ? (float)Sc(22) : 0.f);   /* room for the "opens a settings page" chevron */
        DrawTextBox(g, c->name, g_fontBold, t.X + Sc(56), t.Y + Sc(8), tw, (float)Sc(22), cText, TRUE);
        DrawTextBox(g, c->desc, g_fS, t.X + Sc(56), t.Y + Sc(30), tw, (float)Sc(18), cSub, TRUE);
        if (c->link) {   /* v2.9.3: widgets that have their own settings page show a ">" at the right edge; the whole tile (except the switches) opens it */
            float ax = t.X + t.Width - Sc(18), ay = t.Y + Sc(28), ah = (float)Sc(5);
            GpPen *cp = NULL; GdipCreatePen1(hot ? UiAccent() : cSub, 1.8f, 2, &cp);
            if (cp) {
                GdipSetPenStartCap(cp, 2); GdipSetPenEndCap(cp, 2); GdipSetPenLineJoin(cp, 2);
                GdipDrawLine(g, cp, ax - ah * 0.5f, ay - ah, ax + ah * 0.5f, ay);
                GdipDrawLine(g, cp, ax + ah * 0.5f, ay, ax - ah * 0.5f, ay + ah);
                GdipDeletePen(cp);
            }
        }
        RectF d, cd; DcSwRects(&t, &d, &cd);
        if (c->dock) {
            DrawTextBox(g, L"Dock", g_font, d.X, d.Y, (float)Sc(44), d.Height, cSub, TRUE);
            DcMiniSw(g, d.X + Sc(46), d.Y + (d.Height - Sc(18)) / 2, *c->dock != 0, 1.f);
        } else if (c->link) DrawTextBox(g, L"点击打开设置", g_font, d.X, d.Y, d.Width, d.Height, cSub, TRUE);
        if (c->card >= 0) {
            DrawTextBox(g, L"桌面卡片", g_font, cd.X, cd.Y, (float)Sc(64), cd.Height, cSub, TRUE);
            DcMiniSw(g, cd.X + Sc(68), cd.Y + (cd.Height - Sc(18)) / 2, DcHas(c->card), 1.f);
        }
    }
}
static void DcTileClick(const Row *r, int part, HWND h) {
    (void)h;
    if (part < 1) return;
    if(r->act==200){if(part<=6){g_dcCategory=part-1;g_scroll=0;}return;}
    int i = (part - 1) / 3, k = (part - 1) % 3;
    if (DcChips(r)) { DcToggleKind(i); ApplySettings(); return; }
    const DcTile *tl; int n = DcGroup(r->act, &tl);
    if (i < 0 || i >= n) return;
    const DcTile *c = &tl[i];
    if (k == 0 && c->dock) { *c->dock = !*c->dock; ApplySettings(); }
    else if (k == 1 && c->card >= 0) { DcToggleKind(c->card); ApplySettings(); }
    else if (k == 2 && c->link) SwitchPage(c->link);
    else if (k == 0 && !c->dock && c->link) SwitchPage(c->link);
}
static void DcTilesRow(int P, int grp, const WCHAR *names) {
    const DcTile *t; int n = DcGroup(grp, &t);
    Row *r = NewRow(P, R_WTILES, names, DcRowH96(n, 2, 96)); r->act = grp;
}
static const WCHAR *o_dcmat[2] = { L"磨砂玻璃（毛玻璃）", L"纯色" };
static void DcBuildLibrary(int P) {
    {Row *r=NewRow(P,R_WTILES,L"分类",48);r->act=200;}
    RLink(P, L"桌面卡片", 47, L"把小组件放到桌面上：磨砂玻璃 / 纯色、多种尺寸、叠放与组合");
    RBtn2(P, L"一键全部开启", A_ALLWIDGETON, L"一键全部关闭", A_ALLWIDGETOFF);
    DcTilesRow(P,0,L"通知 控制中心 资源监视器 网速 电池健康 隐私指示");Dep(&g_dcCategory,0,0);
    DcTilesRow(P,1,L"时间与日期 输入法 天气");Dep(&g_dcCategory,1,0);
    RBtn2(P,L"设置天气城市…",A_WXCITY,L"立即刷新天气",A_WXNOW);Dep(&cfg.wxW,1,0);Dep(&g_dcCategory,1,0);
    RTog(P,L"状态栏显示输入法指示",&cfg.sbIme,L"在顶部状态栏右侧显示当前输入法（中 / EN）");Dep(&g_dcCategory,1,0);
    DcTilesRow(P,2,L"系统托盘 布局切换 专注模式 电源 返回桌面 隐藏桌面图标");Dep(&g_dcCategory,2,0);
    DcTilesRow(P,3,L"课程表 速记 计时器 待办 媒体控制");Dep(&g_dcCategory,3,0);
    RBtn(P,L"打开速记",A_OPENNOTE);Dep(&cfg.notes,1,0);Dep(&g_dcCategory,3,0);
    DcTilesRow(P,4,L"自定义小组件");Dep(&g_dcCategory,4,0);
    DcTilesRow(P,5,L"日历 照片墙 已连接的设备 桌面盒子");Dep(&g_dcCategory,5,0);
    PageFooter(P);
}
static void DcBuildPage(int P) {
    RHdr(P, L"桌面卡片");
    RTog(P, L"盒子里的文件使用 Windows 原生右键菜单", &cfg.dcWinMenu, L"开启后在桌面卡片（盒子）内的文件上右键，显示和资源管理器一致的系统右键菜单；关闭则用 MiniDock 自己的菜单");
    RTog(P, L"启用桌面卡片", &g_dcOn, L"在桌面上显示 macOS 风格的小组件卡片：按住拖动、吸附网格；右键调整大小 / 叠放 / 组合 / 外观");
    RHdr(P, L"添加或移除卡片（再点一次移除）");
    { Row *r = NewRow(P, R_WTILES, L"时钟 日历 资源监视器 网速 电池健康 电源 返回桌面 隐藏桌面图标 课程表 速记 待办 媒体控制 照片墙 已连接的设备 自定义小组件 桌面盒子 天气", DcRowH96(DK_N, 3, 44)); r->act = 100; }
    RTxt(P, L"叠放：右键卡片 → “叠放到其它卡片”，之后用鼠标滚轮在这一摞里切换。组合：右键 → “组合到其它卡片”，把几张卡片平铺成一张大卡片。", 52);
    RHdr(P, L"材质");
    RCmb(P, L"卡片材质", &g_dcMat, o_dcmat, 2);
    RSl(P, L"模糊度", &g_dcBlur, 0, 200, L" %"); Dep(&g_dcMat, 0, 0);
    RCol(P, L"纯色（深色模式）", &g_dcColD); Dep(&g_dcMat, 1, 0);
    RCol(P, L"纯色（浅色模式）", &g_dcColL); Dep(&g_dcMat, 1, 0);
    RSl(P, L"不透明度", &g_dcOp, 10, 100, L" %");
    RSl(P, L"圆角", &g_dcRad, 6, 40, L" px");
    RSl(P, L"卡片间距（0 = 紧贴）", &g_dcGapPx, 0, 24, L" px");
    RTog(P, L"卡片颜色跟随小组件主题色", &g_dcFollow, L"开启后桌面卡片的底色（磨砂玻璃上是一层着色，纯色材质是淡色底）跟随“小组件主题色”；在“小组件”页设置主题色");
    RTxt(P, L"纯色的颜色深浅请直接选择颜色；深色 / 浅色模式可以各用一种。单张卡片也可以在右键 → “外观”里单独设置。", 44);
    RHdr(P, L"布局");
    RBtn2(P, L"整理卡片位置", A_DCARR, L"移除全部卡片", A_DCCLR);
}
