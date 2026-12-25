/* ======================= v2.9.4: the 2x1 card size, alternative styles (page dots) =======================
   A 2x1 card is one grid cell high: it shows the one or two things that matter most about its function, in the same
   typographic style everywhere (a big figure, a small caption). Every kind can have several styles per size; the small
   dots at the lower right switch between them (or the card's right-click menu: Style). */
static int DcPxFit(GpGraphics *g, const WCHAR *t, int px, int bold, float maxw) { while (px > 9 && TextWidth(g, t, DcFont(px, bold)) > maxw) px--; return px; }   /* v3.0: the text size that really fits (an estimate cut the time off) */
static int DcVarN(int kind, int size) {
    if (size == DS_T) {
        switch (kind) { case DK_CLOCK: return 3; case DK_CAL: case DK_RES: case DK_NET: case DK_BATT: return 2; default: return 1; }
    }
    if ((size == DS_S || size == DS_M) && kind == DK_CLOCK) return 2;
    if (size == DS_S && (kind == DK_RES || kind == DK_NET)) return 2;
    return 1;
}
static const WCHAR *DcVarName(int kind, int size, int v) {
    static const WCHAR *clkT[3] = { L"大数字时间", L"指针 + 数字", L"日期优先" };
    static const WCHAR *two[2] = { L"样式 1", L"样式 2" };
    if (size == DS_T && kind == DK_CLOCK) return clkT[v % 3];
    if (size == DS_T && kind == DK_CAL) return v ? L"本周一览" : L"今天 + 日程";
    if (size == DS_T && kind == DK_RES) return v ? L"CPU / 内存 大数字" : L"三条进度";
    if (size == DS_T && kind == DK_NET) return v ? L"曲线" : L"上传 / 下载";
    if (size == DS_T && kind == DK_BATT) return v ? L"电量条" : L"电池图标";
    if (kind == DK_CLOCK) return v ? L"数字时间" : L"指针表盘";
    return two[v & 1];
}
static void DcDrawClockDig(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {   /* S / M style 2: digital */
    SYSTEMTIME st; GetLocalTime(&st); WCHAR t[64]; float pad = (float)Sc(12);
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_CLOCK, ci);
    wsprintfW(t, L"%02d:%02d", st.wHour, st.wMinute);
    DcTx(g, t, DcPxFit(g, t, (int)(size == DS_S ? h * 0.27f : h * 0.36f), 1, w - pad * 2.f - 10), 1, x + pad, y + h * 0.18f, w - pad * 2.f, h * 0.40f, L->ink, size == DS_S ? 1 : 0);
    wsprintfW(t, L"%d月%d日 %s", st.wMonth, st.wDay, g_dcWd[st.wDayOfWeek % 7]);
    DcTx(g, t, DcPxFit(g, t, (int)(h * 0.105f), 0, w - pad * 2.f - 10), 0, x + pad, y + h * 0.60f, w - pad * 2.f, h * 0.16f, L->sub, size == DS_S ? 1 : 0);
    if (size == DS_M) { WCHAR t2[64]; DcLunar(st.wYear, st.wMonth, st.wDay, t2); DcTx(g, t2, (int)(h * 0.095f), 0, x + pad, y + h * 0.74f, w - pad * 2.f, h * 0.15f, L->sub, 0); }
}
static void DcDrawResRings(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {   /* S style 2: three small bars */
    ResU *u = &g_dcRes; WCHAR t[32]; (void)size;
    static const WCHAR *nm[3] = { L"CPU", L"内存", L"磁盘" };
    int v[3] = { u->cpu, u->mem, u->disk }; ARGB col[3] = { ARGBC(255, 10, 132, 255), ARGBC(255, 48, 209, 88), ARGBC(255, 255, 159, 10) };
    ARGB tr = L->dark ? ARGBC(46, 255, 255, 255) : ARGBC(40, 0, 0, 0); float pad = (float)Sc(12), rh = (h - pad * 2.f) / 3.f;
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_RES, ci);
    for (int i = 0; i < 3; i++) {
        float ry = y + pad + i * rh, bh = (float)Sc(6); int pv = v[i] < 0 ? 0 : v[i] > 100 ? 100 : v[i];
        DcTx(g, nm[i], Sc(11), 1, x + pad, ry, (float)Sc(34), rh, L->ink, 0);
        wsprintfW(t, L"%d%%", pv); DcTx(g, t, Sc(11), 1, x + w - pad - Sc(34), ry, (float)Sc(34), rh, L->ink, 2);
        float bx = x + pad + Sc(36), bw = w - pad * 2.f - Sc(72);
        DcRR(g, tr, bx, ry + (rh - bh) / 2, bw, bh, bh / 2); DcRR(g, col[i], bx, ry + (rh - bh) / 2, bw * pv / 100.f, bh, bh / 2);
    }
}
static void DcDrawNetAlt(DcSlot *s, int ci, int size, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {   /* S style 2: curve */
    WCHAR a[40], b[40]; float pad = (float)Sc(12); (void)size;
    ARGB cd = ARGBC(255, 10, 132, 255), cu = ARGBC(255, 255, 159, 10);
    NetFmt(g_netRx, a, TRUE); NetFmt(g_netTx, b, TRUE);
    DcHitAdd(s, x, y, w, h, DA_OPEN, DK_NET, ci);
    float mx = 1024.f; for (int i = 0; i < DC_HIST; i++) { if (g_dcDnH[i] > mx) mx = g_dcDnH[i]; if (g_dcUpH[i] > mx) mx = g_dcUpH[i]; }
    DcSpark(g, g_dcDnH, DC_HIST, g_dcHead, x + pad, y + pad, w - pad * 2.f, h * 0.42f, mx, cd);
    DcSpark(g, g_dcUpH, DC_HIST, g_dcHead, x + pad, y + pad, w - pad * 2.f, h * 0.42f, mx, cu);
    DcTx(g, a, (int)(h * 0.13f), 1, x + pad, y + h * 0.56f, w - pad * 2.f, h * 0.17f, cd, 0);
    DcTx(g, b, (int)(h * 0.13f), 1, x + pad, y + h * 0.75f, w - pad * 2.f, h * 0.17f, cu, 0);
}

static void DcDrawT(DcSlot *s, int ci, int kind, int v, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    SYSTEMTIME st; GetLocalTime(&st); WCHAR t[96], t2[64]; float pad = (float)Sc(12);
    ARGB c1 = ARGBC(255, 10, 132, 255), c2 = ARGBC(255, 48, 209, 88), c3 = ARGBC(255, 255, 159, 10);
    ARGB tr = L->dark ? ARGBC(46, 255, 255, 255) : ARGBC(40, 0, 0, 0);
    switch (kind) {
    case DK_CLOCK:
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_CLOCK, ci);
        if (v == 0) {   /* the reference card: a big time, the date and weekday under it */
            wsprintfW(t, L"%02d:%02d", st.wHour, st.wMinute);
            { float mw = w - pad * 2.f; int px = DcPxFit(g, t, (int)(h * 0.60f), 1, mw - 10);   /* the time never gets cut off */
              DcTx(g, t, px, 1, x + pad, y + h * 0.07f, mw, h * 0.60f, L->ink, 0); }
            wsprintfW(t, L"%04d/%02d/%02d %s", st.wYear, st.wMonth, st.wDay, g_dcWd[st.wDayOfWeek % 7]);
            DcTx(g, t, DcPxFit(g, t, (int)(h * 0.185f), 1, w - pad * 2.f - 10), 1, x + pad, y + h * 0.66f, w - pad * 2.f, h * 0.26f, L->sub, 0);
        } else if (v == 1) {
            float r = h / 2 - (float)Sc(9); DcAnalog(g, x + pad + r, y + h / 2, r, L, &st);
            float tx = x + pad * 2 + r * 2, tw = x + w - pad - tx;
            wsprintfW(t, L"%02d:%02d", st.wHour, st.wMinute);
            DcTx(g, t, DcPxFit(g, t, (int)(h * 0.36f), 1, tw - 10), 1, tx, y + h * 0.16f, tw, h * 0.40f, L->ink, 0);
            wsprintfW(t, L"%d/%d %s", st.wMonth, st.wDay, g_dcWd[st.wDayOfWeek % 7]);
            DcTx(g, t, DcPxFit(g, t, (int)(h * 0.17f), 0, tw - 10), 0, tx, y + h * 0.58f, tw, h * 0.26f, L->sub, 0);
        } else {
            wsprintfW(t, L"%d", st.wDay);
            DcTx(g, t, (int)(h * 0.66f), 1, x + pad, y + h * 0.02f, w * 0.40f, h * 0.84f, L->ink, 0);
            float tx = x + w * 0.40f + pad * 0.6f, tw = x + w - pad - tx;
            wsprintfW(t, L"%d月 %s", st.wMonth, g_dcWd[st.wDayOfWeek % 7]);
            DcTx(g, t, (int)(h * 0.20f), 1, tx, y + h * 0.16f, tw, h * 0.28f, ARGBC(255, 255, 69, 58), 0);
            wsprintfW(t, L"%02d:%02d", st.wHour, st.wMinute);
            DcTx(g, t, (int)(h * 0.22f), 0, tx, y + h * 0.48f, tw, h * 0.28f, L->ink, 0);
            DcLunar(st.wYear, st.wMonth, st.wDay, t2); DcTx(g, t2, (int)(h * 0.15f), 0, tx, y + h * 0.74f, tw, h * 0.2f, L->sub, 0);
        }
        break;
    case DK_CAL: {
        ARGB red = ARGBC(255, 255, 69, 58), acc = PopTheme(cfg.calOwn, cfg.calCol, ARGBC(255, 255, 87, 34));
        CalLoad();
        int today = DaysFromCivil(st.wYear, st.wMonth, st.wDay);
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_CAL, ci);
        if (v == 1) {   /* this week: seven columns, today filled */
            static const WCHAR *dn[7] = { L"一", L"二", L"三", L"四", L"五", L"六", L"日" };
            int mon = today - (st.wDayOfWeek + 6) % 7; float cw = (w - pad * 2.f) / 7.f;
            for (int i = 0; i < 7; i++) {
                int ymd = DaysToYmd(mon + i); BOOL td = mon + i == today; float cx = x + pad + i * cw;
                DcTx(g, dn[i], (int)(h * 0.15f), 0, cx, y + h * 0.10f, cw, h * 0.22f, i >= 5 ? red : L->sub, 1);
                if (td) DcEll(g, acc, cx + cw / 2 - h * 0.21f, y + h * 0.36f, h * 0.42f, h * 0.42f);
                wsprintfW(t, L"%d", ymd % 100);
                DcTx(g, t, (int)(h * 0.22f), td ? 1 : 0, cx, y + h * 0.36f, cw, h * 0.42f, td ? ARGBC(255, 255, 255, 255) : L->ink, 1);
            }
            break;
        }
        wsprintfW(t, L"%s", g_dcWd[st.wDayOfWeek % 7]);
        DcTx(g, t, (int)(h * 0.17f), 1, x + pad, y + h * 0.08f, w * 0.34f, h * 0.24f, red, 0);
        wsprintfW(t, L"%d", st.wDay);
        DcTx(g, t, (int)(h * 0.50f), 1, x + pad, y + h * 0.26f, w * 0.34f, h * 0.66f, L->ink, 0);
        {   /* the next event of today, else a quiet line */
            float ex = x + w * 0.36f + pad * 0.4f, ew = x + w - pad - ex; int best = -1, nowM = st.wHour * 60 + st.wMinute;
            for (int i = 0; i < g_nev; i++) if (CalEvOnDay(&g_ev[i], today) && (best < 0 || g_ev[i].sm < g_ev[best].sm)) { if (g_ev[i].sm + 60 >= nowM || best < 0) best = i; }
            DcRR(g, L->line, ex - Sc(6), y + pad, 1.f, h - pad * 2.f, 0.f);
            if (best < 0) DcTx(g, L"今天没有日程", (int)(h * 0.17f), 0, ex, y + h * 0.30f, ew, h * 0.3f, L->sub, 0);
            else {
                WCHAR tm[16]; DcFmtMin(g_ev[best].sm, tm);
                DcRR(g, acc, ex, y + h * 0.18f, 3.f, h * 0.60f, 1.5f);
                DcFit(g, g_ev[best].title, DcFont((int)(h * 0.19f), 1), ew - Sc(10), t, 96);
                DcTx(g, t, (int)(h * 0.19f), 1, ex + Sc(8), y + h * 0.16f, ew - Sc(8), h * 0.30f, L->ink, 0);
                DcTx(g, tm, (int)(h * 0.16f), 0, ex + Sc(8), y + h * 0.50f, ew - Sc(8), h * 0.26f, L->sub, 0);
            }
        }
        break; }
    case DK_RES: {
        ResU *u = &g_dcRes; DcHitAdd(s, x, y, w, h, DA_OPEN, DK_RES, ci);
        if (v == 1) {   /* CPU and memory as two big figures */
            const WCHAR *nm[2] = { L"CPU", L"内存" }; int val[2] = { u->cpu, u->mem }; ARGB col[2] = { u->cpu > 85 ? ARGBC(255, 255, 69, 58) : c1, c2 };
            float cw = (w - pad * 2.f) / 2.f;
            for (int i = 0; i < 2; i++) {
                float cx = x + pad + i * cw; int pv = val[i] < 0 ? 0 : val[i] > 100 ? 100 : val[i];
                DcTx(g, nm[i], (int)(h * 0.16f), 1, cx, y + h * 0.08f, cw, h * 0.2f, L->sub, 0);
                wsprintfW(t, L"%d%%", pv); DcTx(g, t, (int)(h * 0.38f), 1, cx, y + h * 0.24f, cw, h * 0.46f, L->ink, 0);
                DcRR(g, tr, cx, y + h * 0.78f, cw - pad, (float)Sc(5), 2.5f); DcRR(g, col[i], cx, y + h * 0.78f, (cw - pad) * pv / 100.f, (float)Sc(5), 2.5f);
            }
            break;
        }
        {   static const WCHAR *nm[3] = { L"CPU", L"内存", L"磁盘" }; int val[3] = { u->cpu, u->mem, u->disk }; ARGB col[3] = { c1, c2, c3 };
            float rh = (h - pad * 1.2f) / 3.f;
            for (int i = 0; i < 3; i++) {
                float ry = y + pad * 0.6f + i * rh, bh = (float)Sc(6); int pv = val[i] < 0 ? 0 : val[i] > 100 ? 100 : val[i];
                DcTx(g, nm[i], Sc(11), 1, x + pad, ry, (float)Sc(34), rh, L->ink, 0);
                wsprintfW(t, L"%d%%", pv); DcTx(g, t, Sc(11), 1, x + w - pad - Sc(36), ry, (float)Sc(36), rh, L->ink, 2);
                float bx = x + pad + Sc(38), bw = w - pad * 2.f - Sc(76);
                DcRR(g, tr, bx, ry + (rh - bh) / 2, bw, bh, bh / 2); DcRR(g, col[i], bx, ry + (rh - bh) / 2, bw * pv / 100.f, bh, bh / 2);
            } }
        break; }
    case DK_NET: {
        WCHAR a[40], b[40]; ARGB cd = c1, cu = c3; NetFmt(g_netRx, a, TRUE); NetFmt(g_netTx, b, TRUE);
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_NET, ci);
        if (v == 1) {
            float lw = w * 0.5f, mx = 1024.f; for (int i = 0; i < DC_HIST; i++) { if (g_dcDnH[i] > mx) mx = g_dcDnH[i]; if (g_dcUpH[i] > mx) mx = g_dcUpH[i]; }
            DcTx(g, a, (int)(h * 0.20f), 1, x + pad, y + h * 0.14f, lw - pad, h * 0.3f, cd, 0);
            DcTx(g, b, (int)(h * 0.20f), 1, x + pad, y + h * 0.52f, lw - pad, h * 0.3f, cu, 0);
            DcSpark(g, g_dcDnH, DC_HIST, g_dcHead, x + lw, y + pad, w - lw - pad, h - pad * 2.f, mx, cd);
            DcSpark(g, g_dcUpH, DC_HIST, g_dcHead, x + lw, y + pad, w - lw - pad, h - pad * 2.f, mx, cu);
            break;
        }
        {   float cw = (w - pad * 2.f) / 2.f;
            DcTx(g, L"↓ 下载", (int)(h * 0.15f), 1, x + pad, y + h * 0.10f, cw, h * 0.2f, cd, 0);
            DcTx(g, a, (int)(h * 0.27f), 1, x + pad, y + h * 0.34f, cw, h * 0.4f, L->ink, 0);
            DcTx(g, L"↑ 上传", (int)(h * 0.15f), 1, x + pad + cw, y + h * 0.10f, cw, h * 0.2f, cu, 0);
            DcTx(g, b, (int)(h * 0.27f), 1, x + pad + cw, y + h * 0.34f, cw, h * 0.4f, L->ink, 0); }
        break; }
    case DK_BATT: {
        int chg = 0, pct = SbBattery(&chg); SYSTEM_POWER_STATUS ps; BOOL have = GetSystemPowerStatus(&ps);
        ARGB gc = pct >= 0 && pct <= 20 && !chg ? ARGBC(255, 255, 69, 58) : (chg ? c2 : L->ink);
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_BATT, ci);
        if (pct < 0) { DcTx(g, L"未检测到电池", (int)(h * 0.2f), 1, x, y, w, h, L->sub, 1); break; }
        const WCHAR *stt = !have ? L"" : (ps.ACLineStatus == 1 ? (chg ? L"正在充电" : L"已接通电源") : L"使用电池");
        wsprintfW(t, L"%d%%", pct);
        if (v == 1) {
            DcTx(g, t, (int)(h * 0.42f), 1, x + pad, y + h * 0.04f, w - pad * 2.f, h * 0.52f, L->ink, 0);
            DcTx(g, stt, (int)(h * 0.16f), 0, x + pad, y + h * 0.50f, w * 0.5f, h * 0.2f, L->sub, 0);
            DcRR(g, tr, x + pad, y + h * 0.80f, w - pad * 2.f, (float)Sc(6), 3.f); DcRR(g, gc, x + pad, y + h * 0.80f, (w - pad * 2.f) * pct / 100.f, (float)Sc(6), 3.f);
            break;
        }
        {   float bh = h * 0.40f, bw = bh * 2.05f;
            MIcoBattery(g, x + pad, y + (h - bh) / 2, bw, bh, pct, chg != 0, DcK(gc));
            float tx = x + pad * 1.6f + bw, tw = x + w - pad - tx;
            DcTx(g, t, (int)(h * 0.36f), 1, tx, y + h * 0.10f, tw, h * 0.46f, L->ink, 0);
            DcTx(g, stt, (int)(h * 0.16f), 0, tx, y + h * 0.58f, tw, h * 0.26f, L->sub, 0); }
        break; }
    case DK_POWER: {
        static const int act[4] = { 0, 1, 3, 2 }; float gap = (float)Sc(6), bw = (w - pad * 2.f - gap * 3) / 4.f, bh = h - pad * 1.4f;
        for (int k = 0; k < 4; k++) {
            float bx = x + pad + k * (bw + gap), by = y + (h - bh) / 2; BOOL armed = s->armAct == k + 1 && GetTickCount() - s->armT < 3000, hot = s->hover == 100 + k;
            DcRR(g, armed ? ARGBC(255, 255, 69, 58) : (hot ? (L->dark ? ARGBC(70, 255, 255, 255) : ARGBC(46, 0, 0, 0)) : (L->dark ? ARGBC(36, 255, 255, 255) : ARGBC(24, 0, 0, 0))), bx, by, bw, bh, (float)Sc(12));
            float gs = (bw < bh ? bw : bh) * 0.52f; DrawPowerActionGlyph(g, bx + (bw - gs) / 2, by + (bh - gs) / 2, gs, act[k], DcK(armed ? ARGBC(255, 255, 255, 255) : L->ink));
            DcHitAdd(s, bx, by, bw, bh, DA_POWER, k, ci);
        }
        break; }
    case DK_DESK: case DK_HIC: {
        BOOL desk = kind == DK_DESK; float is = h * 0.52f;
        DcHitAdd(s, x, y, w, h, DA_OPEN, kind, ci);
        if (desk) { StrokeRR(g, DcK(L->ink), (float)Sc(2), x + pad, y + (h - is * 0.7f) / 2, is, is * 0.7f, (float)Sc(4)); if (g_deskActive) DcRR(g, L->acc, x + pad + is * 0.18f, y + (h - is * 0.7f) / 2 + is * 0.14f, is * 0.64f, is * 0.42f, (float)Sc(2)); }
        else MIcoHic(g, x + pad + is / 2, y + h / 2, is, DcK(L->ink));
        DcTx(g, desk ? (g_deskActive ? L"恢复窗口" : L"返回桌面") : (DesktopIconsHidden() ? L"显示图标" : L"隐藏图标"), (int)(h * 0.22f), 1, x + pad * 1.6f + is, y, w - pad * 2.6f - is, h, L->ink, 0);
        break; }
    case DK_TT: {
        DcLesson ls[12]; int n = DcTtToday(ls, 12, 0), nowM = st.wHour * 60 + st.wMinute, pick = -1;
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_TT, ci);
        for (int i = 0; i < n; i++) if (ls[i].e > nowM) { pick = i; break; }
        if (n == 0) { DcTx(g, L"今天没有课", (int)(h * 0.22f), 1, x, y, w, h, L->sub, 1); break; }
        if (pick < 0) { DcTx(g, L"今天的课上完了", (int)(h * 0.22f), 1, x, y, w, h, L->sub, 1); break; }
        { ARGB cc = ARGBC(255, GetRValue(ls[pick].color), GetGValue(ls[pick].color), GetBValue(ls[pick].color)); WCHAR a[16], b[16];
          DcRR(g, cc, x + pad, y + h * 0.16f, 4.f, h * 0.68f, 2.f);
          DcFit(g, ls[pick].name, DcFont((int)(h * 0.24f), 1), w - pad * 2.f - Sc(12), t, 96);
          DcTx(g, t, (int)(h * 0.24f), 1, x + pad + Sc(12), y + h * 0.12f, w - pad * 2.f - Sc(12), h * 0.34f, L->ink, 0);
          DcFmtMin(ls[pick].s, a); DcFmtMin(ls[pick].e, b); wsprintfW(t, L"%s - %s  %s", a, b, ls[pick].room);
          DcTx(g, t, (int)(h * 0.17f), 0, x + pad + Sc(12), y + h * 0.52f, w - pad * 2.f - Sc(12), h * 0.3f, L->sub, 0); }
        break; }
    case DK_NOTE: {
        NotesLoad(); int best = -1; DcHitAdd(s, x, y, w, h, DA_OPEN, DK_NOTE, ci);
        for (int i = 0; i < g_nNotes; i++) if (best < 0 || CompareFileTime(&g_notes[i].ft, &g_notes[best].ft) > 0) best = i;
        if (best < 0) { DcTx(g, L"还没有速记，点一下新建", (int)(h * 0.18f), 0, x, y, w, h, L->sub, 1); break; }
        DcFit(g, g_notes[best].title, DcFont((int)(h * 0.22f), 1), w - pad * 2.f, t, 96);
        DcTx(g, t, (int)(h * 0.22f), 1, x + pad, y + h * 0.10f, w - pad * 2.f, h * 0.32f, ARGBC(255, 255, 204, 0), 0);
        DcSnippet(g_notes[best].txt, 28, t); DcTx(g, t, (int)(h * 0.17f), 0, x + pad, y + h * 0.46f, w - pad * 2.f, h * 0.46f, L->sub, 0);
        break; }
    case DK_TODO: {
        DcToolEnsure(); int n = g_dcTool.nT, done = 0, first = -1; ARGB grn = c2;
        for (int i = 0; i < n; i++) { if (g_dcTool.done[i]) done++; else if (first < 0) first = i; }
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_TODO, ci);
        wsprintfW(t, L"%d / %d", done, n); DcTx(g, t, (int)(h * 0.16f), 0, x + w - pad - Sc(70), y + h * 0.08f, (float)Sc(70), h * 0.22f, L->sub, 2);
        DcTx(g, L"待办", (int)(h * 0.18f), 1, x + pad, y + h * 0.08f, w * 0.4f, h * 0.24f, grn, 0);
        if (first < 0) DcTx(g, n ? L"全部完成 ✓" : L"没有待办", (int)(h * 0.22f), 1, x + pad, y + h * 0.40f, w - pad * 2.f, h * 0.4f, L->ink, 0);
        else { DcFit(g, g_dcTool.todo[first], DcFont((int)(h * 0.22f), 1), w - pad * 2.f, t, 96); DcTx(g, t, (int)(h * 0.22f), 1, x + pad, y + h * 0.40f, w - pad * 2.f, h * 0.4f, L->ink, 0); DcHitAdd(s, x + pad, y + h * 0.40f, w - pad * 2.f, h * 0.4f, DA_TODO, first, ci); }
        break; }
    case DK_MEDIA: {
        g_mdCardTick = GetTickCount() | 1; MdEnsure(); MdInfo m; BOOL have = MdSnap(&m);
        float cs = h - pad * 1.4f, cx0 = x + pad * 0.7f, cy0 = y + (h - cs) / 2;
        DcHitAdd(s, x, y, w, h, DA_OPEN, DK_MEDIA, ci);
        if (have && MdHasCover()) MdDrawCover(g, cx0, cy0, cs, cs * 0.16f);
        else { DcRR(g, L->dark ? ARGBC(60, 255, 255, 255) : ARGBC(34, 0, 0, 0), cx0, cy0, cs, cs, cs * 0.16f); MIcoMedia(g, cx0 + cs / 2, cy0 + cs / 2, cs * 0.5f, DcK(L->sub)); }
        float bs = h * 0.5f, tx = cx0 + cs + pad * 0.7f, tw = x + w - pad - bs - tx;
        DcFit(g, have && m.title[0] ? m.title : L"没有正在播放", DcFont((int)(h * 0.20f), 1), tw, t, 96);
        DcTx(g, t, (int)(h * 0.20f), 1, tx, y + h * 0.18f, tw, h * 0.3f, have ? L->ink : L->sub, 0);
        DcTx(g, m.artist[0] ? m.artist : (have ? L"" : L"打开音乐或视频"), (int)(h * 0.16f), 0, tx, y + h * 0.50f, tw, h * 0.28f, L->sub, 0);
        { float bx = x + w - pad - bs / 2, by = y + h / 2; MdGlyph(g, m.status == 4 ? 1 : 0, bx, by, bs * 0.55f, DcK(have ? L->ink : L->sub)); DcHitAdd(s, bx - bs / 2, by - bs / 2, bs, bs, DA_MD, 0, ci); }
        break; }
    }
}
/* the style dots: lower right, one per style; a click on a dot switches (hit areas are added last so they win over the card's own click) */
static void DcVarDots(DcSlot *s, int ci, int n, int cur, float x, float y, float w, float h, const DcLook *L, GpGraphics *g) {
    if (!s->tracking) return;   /* v3.0: the style dots only show while the pointer is over the card */
    float d = (float)Sc(5), gp = (float)Sc(5), tot = n * d + (n - 1) * gp, dx = x + w - Sc(11) - tot, dy = y + h - Sc(10) - d;
    for (int i = 0; i < n; i++) {
        DcEll(g, i == cur ? L->ink : (L->sub & 0x00FFFFFFu) | 0x66000000u, dx + i * (d + gp), dy, d, d);
        DcHitAdd(s, dx + i * (d + gp) - gp / 2, dy - Sc(5), d + gp, d + Sc(10), DA_VAR, i, ci);
    }
}
