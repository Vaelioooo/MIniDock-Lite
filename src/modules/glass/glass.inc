/* ======================= materials: fine frosted glass + liquid glass =======================
   Every surface already keeps a small, blurred copy of what lies behind it. This module
     1. prepares that copy (GlassFilter: three box passes ~ gaussian, vibrancy, light tint), and
     2. paints it at full resolution (GlassDraw): grain and a soft top light for frosted glass;
        edge refraction, a slight colour fringe and specular rims for liquid glass.
   The painter's buffer lives only for the duration of one paint: nothing is cached. */
static BOOL LgOn(int surf) {
    if (EcoActive()) return FALSE;
    switch (surf) {
    case GS_DOCK: return cfg.lgOn && cfg.lgDock; case GS_BAR: return cfg.sbMat==2; case GS_POP: return cfg.sbPopFrost==2;
    case GS_MENU: return cfg.menuFrost==2; case GS_CARD: return cfg.lgOn && cfg.lgCard; case GS_LP: return cfg.lpMat==2; case GS_GRID: return cfg.gridFrost==2;
    case GS_GROUP: return cfg.groupFrost==2;
    case GS_ISLAND: return cfg.lgOn && cfg.lgDock;
    }
    return FALSE;
}
static int ClampI(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
/* liquid glass blur radius in snapshot pixels (scale = screen pixels per snapshot pixel); slider 0 = clear glass */
static int LgRadius(int scale) { if (scale < 1) scale = 1; return (ClampI(cfg.lgBlur, 0, 100) * 22 / 100 + scale / 2) / scale; }
/* the solid wash that pop-ups / menus / the status bar put over their glass is much thinner on liquid glass */
static int LgWash(int alpha, int surf) { return LgOn(surf) ? alpha * 55 / 100 : alpha; }
/* everything that changes how the materials look, for the "has anything changed" checks */
static int LgStamp(void) {
    unsigned int v = cfg.fgGrain;
    v = v * 131 + cfg.lgOn; v = v * 131 + cfg.lgBlur; v = v * 131 + cfg.lgLens; v = v * 131 + cfg.lgShine; v = v * 131 + cfg.lgCard;
    v=v*131u+cfg.sbMat;v=v*131u+cfg.lpMat;v=v*131u+cfg.sbPopFrost;v=v*131u+cfg.menuFrost;v=v*131u+cfg.groupFrost;v=v*131u+cfg.gridFrost;
    return (int)v;
}

/* blur (radius r, three passes) + saturation boost (sat, 256 = unchanged) + tint (tt of 255); alpha forced opaque */
static void GlassFilter(BYTE *bits, int w, int h, int r, int sat, int tr, int tg, int tb, int tt) {
    if (r > 0) {
        BYTE *tmp = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4);
        if (tmp) {
            for (int p = 0; p < 3; p++) { BlurPass(bits, tmp, w, h, r, TRUE); BlurPass(tmp, bits, w, h, r, FALSE); }
            HeapFree(GetProcessHeap(), 0, tmp);
        }
    }
    tt = ClampI(tt, 0, 255);
    for (int i = 0; i < w * h; i++) {
        BYTE *q = bits + i * 4;
        int lum = (q[2] * 77 + q[1] * 150 + q[0] * 29) >> 8;
        int b = ClampI(lum + (q[0] - lum) * sat / 256, 0, 255);
        int g = ClampI(lum + (q[1] - lum) * sat / 256, 0, 255);
        int rr = ClampI(lum + (q[2] - lum) * sat / 256, 0, 255);
        q[0] = (BYTE)((b * (255 - tt) + tb * tt) / 255);
        q[1] = (BYTE)((g * (255 - tt) + tg * tt) / 255);
        q[2] = (BYTE)((rr * (255 - tt) + tr * tt) / 255);
        q[3] = 255;
    }
}

/* the per-pixel painter runs every frame while the dock magnifies: build it for speed even though the program is built for size */
#if defined(__GNUC__) && !defined(__clang__)
#define GLASS_FAST __attribute__((optimize("O3")))
#else
#define GLASS_FAST
#endif
/* bilinear fetch of one BGRA pixel; fx / fy already clamped, in 1/256 of a source pixel. Two channel pairs per multiply. */
static inline unsigned GlassTap(const BYTE *src, int sw, int sh, int fx, int fy) {
    int x = fx >> 8, y = fy >> 8;
    unsigned ax = fx & 255, ay = fy & 255;
    const DWORD *r0 = (const DWORD *)src + (SIZE_T)y * sw, *r1 = y + 1 < sh ? r0 + sw : r0;
    int x1 = x + 1 < sw ? x + 1 : x;
    DWORD a = r0[x], b = r0[x1], c = r1[x], d = r1[x1];
    DWORD rb0 = (((a & 0x00FF00FF) * (256 - ax) + (b & 0x00FF00FF) * ax) >> 8) & 0x00FF00FF;
    DWORD ag0 = ((((a >> 8) & 0x00FF00FF) * (256 - ax) + ((b >> 8) & 0x00FF00FF) * ax) >> 8) & 0x00FF00FF;
    DWORD rb1 = (((c & 0x00FF00FF) * (256 - ax) + (d & 0x00FF00FF) * ax) >> 8) & 0x00FF00FF;
    DWORD ag1 = ((((c >> 8) & 0x00FF00FF) * (256 - ax) + ((d >> 8) & 0x00FF00FF) * ax) >> 8) & 0x00FF00FF;
    DWORD rb = ((rb0 * (256 - ay) + rb1 * ay) >> 8) & 0x00FF00FF;
    DWORD ag = (ag0 * (256 - ay) + ag1 * ay) & 0xFF00FF00;
    return rb | ag;
}
static int GlassFix(float v, int n) { return v <= 0.f ? 0 : v >= (float)(n - 1) ? (n - 1) << 8 : (int)(v * 256.f); }

/* the pixel work, free of any OS call: fills bw x bh premultiplied BGRA pixels.
   (ox,oy) = position of the output's first pixel inside the panel (usually -frac(x), -frac(y)) */
GLASS_FAST static void GlassShade(BYTE *out, int bw, int bh, float ox, float oy, int nseedx, int nseedy,
                       const BYTE *src, int sw, int sh, float sx, float sy, float sW, float sH,
                       float w, float h, float rad, float op, BOOL liquid, float dp, int lens, int shineP, int grainP) {
    float hw = w / 2.f, hh = h / 2.f, mh = hw < hh ? hw : hh;
    float r = rad > mh ? mh : rad < 0.f ? 0.f : rad;
    float bez = 28.f * dp; if (bez > mh) bez = mh; if (bez < 1.f) bez = 1.f;
    float push = liquid ? lens * 0.55f * dp : 0.f; if (push > mh * 0.9f) push = mh * 0.9f;
    float shine = liquid ? shineP / 100.f : 0.45f;
    int grain = liquid ? 0 : grainP * 9 / 100;
    float kx = sW / w, ky = sH / h, rimW = 1.6f * dp;
    int aMax = (int)(255.f * (op > 1.f ? 1.f : op));
    for (int j = 0; j < bh; j++) {
        BYTE *q = out + (SIZE_T)j * bw * 4;
        float v = oy + j + 0.5f, dy = v - hh, ady = dy < 0 ? -dy : dy, qy = ady - (hh - r);
        float top = 1.f - v / h; if (top < 0.f) top = 0.f;
        for (int i = 0; i < bw; i++, q += 4) {
            float u = ox + i + 0.5f, dx = u - hw, adx = dx < 0 ? -dx : dx, qx = adx - (hw - r);
            float d, nx = 0.f, ny = 0.f;
            if (qx > 0.f && qy > 0.f) {
                float l = sqrtf(qx * qx + qy * qy); d = l - r;
                if (l > 0.001f) { nx = qx / l; ny = qy / l; }
            } else if (qx > qy) { d = qx - r; nx = 1.f; }
            else { d = qy - r; ny = 1.f; }
            float cov = 0.5f - d;
            if (cov <= 0.f) { q[0] = q[1] = q[2] = q[3] = 0; continue; }
            if (cov > 1.f) cov = 1.f;
            if (dx < 0) nx = -nx;
            if (dy < 0) ny = -ny;
            float t = d < 0.f ? -d : 0.f;
            int c0, c1, c2;
            if (liquid && t < bez) {   /* the thick rounded edge: a convex lens that shows the inside compressed, red and blue split a little */
                float k = 1.f - t / bez, m = push * k * k;
                c1 = (GlassTap(src, sw, sh, GlassFix(sx + (u - nx * m) * kx - 0.5f, sw), GlassFix(sy + (v - ny * m) * ky - 0.5f, sh)) >> 8) & 255;
                c0 = GlassTap(src, sw, sh, GlassFix(sx + (u - nx * m * 0.86f) * kx - 0.5f, sw), GlassFix(sy + (v - ny * m * 0.86f) * ky - 0.5f, sh)) & 255;
                c2 = (GlassTap(src, sw, sh, GlassFix(sx + (u - nx * m * 1.14f) * kx - 0.5f, sw), GlassFix(sy + (v - ny * m * 1.14f) * ky - 0.5f, sh)) >> 16) & 255;
            } else {
                unsigned px = GlassTap(src, sw, sh, GlassFix(sx + u * kx - 0.5f, sw), GlassFix(sy + v * ky - 0.5f, sh));
                c0 = px & 255; c1 = (px >> 8) & 255; c2 = (px >> 16) & 255;
            }
            float light = top * top * (liquid ? 0.10f : 0.055f) * shine;   /* soft light from above */
            float nl = -(nx * 0.55f + ny * 0.83f);                         /* light comes from the upper left */
            if (t < rimW) {
                float e = 1.f - t / rimW, f = liquid ? 0.28f + 1.05f * nl * nl : (nl > 0.f ? 0.15f + 0.45f * nl : 0.10f);
                light += e * f * shine;
            }
            if (liquid && t < bez) { float k = 1.f - t / bez; light += k * k * k * (0.12f + 0.10f * nl) * shine; }
            if (light > 0.f) {
                int a = (int)(light * 256.f); if (a > 230) a = 230;
                c0 += ((255 - c0) * a) >> 8; c1 += ((255 - c1) * a) >> 8; c2 += ((255 - c2) * a) >> 8;
            }
            if (grain) {   /* fixed per-pixel noise: the sand-blasted surface, stable while the panel repaints */
                unsigned n = (unsigned)(nseedx + i) * 374761393u + (unsigned)(nseedy + j) * 668265263u;
                n = (n ^ (n >> 13)) * 1274126177u;
                int z = (int)((n >> 24) % (unsigned)(2 * grain + 1)) - grain;
                c0 = ClampI(c0 + z, 0, 255); c1 = ClampI(c1 + z, 0, 255); c2 = ClampI(c2 + z, 0, 255);
            }
            int al = (int)(aMax * cov + 0.5f);
            q[0] = (BYTE)(c0 * al / 255); q[1] = (BYTE)(c1 * al / 255); q[2] = (BYTE)(c2 * al / 255); q[3] = (BYTE)al;
        }
    }
}

/* paint the rounded panel (x,y,w,h) from the source rectangle (sx,sy,sW,sH) of the snapshot. FALSE = caller falls back. */
typedef struct GlassPlateCache {
    BYTE *out;
    int sw, sh, bw, bh, dpi, lens, shine, grain, liquid;
    int qx, qy, qw, qh, qsx, qsy, qsW, qsH;
    float rad, op;
    unsigned age, gen;
} GlassPlateCache;
#define GPC_COUNT 10
static GlassPlateCache g_gpc[GPC_COUNT];
static int g_gpcNext;
static unsigned g_gpcGen = 1;
/* The backdrop snapshot in the cache key below is not the source bitmap: when the desktop
   behind the panel changes, the shaded plate must be rebuilt even though its geometry stays
   identical. Call this whenever the frosted source has been refreshed. */
static void GlassInvalidate(void) {
    if (++g_gpcGen == 0) g_gpcGen = 1;
    /* Old-generation plates can never be reused. Return their memory right away instead of
       letting stale full-window plates sit in the ring until it wraps. */
    for (int k = 0; k < GPC_COUNT; k++) if (g_gpc[k].out) { HeapFree(GetProcessHeap(), 0, g_gpc[k].out); g_gpc[k].out = NULL; }
    g_gpcNext = 0;
}

static BOOL GlassDraw(GpGraphics *g, const BYTE *src, int sw, int sh, float sx, float sy, float sW, float sH,
                      float x, float y, float w, float h, float rad, float op, BOOL liquid) {
    if (!src || sw < 1 || sh < 1 || w < 1.f || h < 1.f || op <= 0.01f) return FALSE;
    int ix = (int)floorf(x), iy = (int)floorf(y), bw = (int)ceilf(x + w) - ix, bh = (int)ceilf(y + h) - iy;
    if (bw < 1 || bh < 1 || bw > 8192 || bh > 8192) return FALSE;
    /* Hover changes the bar width every frame, and sweeping back and forth revisits the
       same widths. Keep 48 shaded plates (ring by age); this avoids rerunning the blur
       loop each time the pointer swings back over a previously visited width. */
    int dpi = g_dpi, lens = ClampI(cfg.lgLens, 0, 100), shine = ClampI(cfg.lgShine, 0, 100), grain = ClampI(cfg.fgGrain, 0, 100);
    /* Dock width eases during hover, so exact geometry never repeats. Bucket the smooth
       dimensions and reuse a plate across the small change; it is stretched the few px
       needed while animating. When still, the geometry is exact and no stretch occurs. */
    int qx = (int)floorf(x / 128.f + 0.5f), qy = (int)floorf(y / 16.f + 0.5f);
    int qw = (int)floorf(w / 128.f + 0.5f), qh = (int)floorf(h / 16.f + 0.5f);
    int qsx = (int)floorf(sx / 64.f + 0.5f), qsy = (int)floorf(sy / 16.f + 0.5f);
    int qsW = (int)floorf(sW / 64.f + 0.5f), qsH = (int)floorf(sH / 16.f + 0.5f);
    for (int k = 0; k < GPC_COUNT; k++) if (g_gpc[k].out) g_gpc[k].age++;
    GlassPlateCache *ce = NULL;
    for (int k = 0; k < GPC_COUNT; k++) {
        GlassPlateCache *q = &g_gpc[k];
        if (q->out && q->bw == bw && q->bh == bh && q->sw == sw && q->sh == sh && q->dpi == dpi &&
            q->lens == lens && q->shine == shine && q->grain == grain && q->liquid == (int)liquid &&
            q->qx == qx && q->qy == qy && q->qw == qw && q->qh == qh && q->qsx == qsx && q->qsy == qsy && q->qsW == qsW && q->qsH == qsH &&
            q->rad == rad && q->op == op && q->gen == g_gpcGen && q->age < 240) { ce = q; break; }
    }
    if (!ce) {
        ce = &g_gpc[g_gpcNext];
        g_gpcNext = (g_gpcNext + 1) % GPC_COUNT;
        BYTE *no = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)bw * bh * 4);
        if (!no) return FALSE;
        GlassShade(no, bw, bh, ix - x, iy - y, ix, iy, src, sw, sh, sx, sy, sW, sH, w, h, rad, op, liquid,
                   (float)dpi / 96.f, lens, shine, grain);
        if (ce->out) HeapFree(GetProcessHeap(), 0, ce->out);
        ce->out = no; ce->age = 0; ce->gen = g_gpcGen; ce->sw = sw; ce->sh = sh; ce->bw = bw; ce->bh = bh; ce->dpi = dpi; ce->lens = lens; ce->shine = shine; ce->grain = grain; ce->liquid = (int)liquid;
        ce->qx = qx; ce->qy = qy; ce->qw = qw; ce->qh = qh; ce->qsx = qsx; ce->qsy = qsy; ce->qsW = qsW; ce->qsH = qsH; ce->rad = rad; ce->op = op;
    }
    GpBitmap *bm = NULL;
    BOOL ok = GdipCreateBitmapFromScan0(bw, bh, bw * 4, PXF_PARGB, ce->out, &bm) == 0 && bm;
    /* The plate is already blurred; bilinear is enough for the few-pixel animation stretch. */
    GdipSetInterpolationMode(g, 3);
    if (ok) GdipDrawImageRectRect(g, bm, (REAL)ix, (REAL)iy, (REAL)bw, (REAL)bh, 0, 0, (REAL)ce->bw, (REAL)ce->bh, 2, NULL, NULL, NULL);
    GdipSetInterpolationMode(g, 7);
    if (bm) GdipDisposeImage(bm);
    return ok;
}
