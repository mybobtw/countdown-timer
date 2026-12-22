// digit_render.cpp - 20 種數字顯示風格的繪製
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
// 所有顏色皆由 fg、surface、card、border 推導；陰影只往 surfPole、高光只往 inkPole，對比度不會低於檢查值。
#include <windows.h>
#include <gdiplus.h>
#include <cmath>
#include <cwchar>
#include <memory>
#include <vector>
#include "digit_render.h"
#include "digit_style.h"
#include "gdip_util.h"

#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;

namespace {

// ---------- 共用幾何 ----------
// 節點：0=左上 1=右上 2=左中 3=右中 4=左下 5=右下 6=中心 7=上中 8=下中
PointF Node(const RectF& r, int n) {
    const REAL l = r.X, c = r.X + r.Width / 2, rt = r.X + r.Width, t = r.Y, m = r.Y + r.Height / 2, b = r.Y + r.Height;
    const PointF pts[9] = {PointF(l, t), PointF(rt, t), PointF(l, m), PointF(rt, m), PointF(l, b), PointF(rt, b),
                           PointF(c, m), PointF(c, t), PointF(c, b)};
    return pts[n];
}
RectF Inset(const RectF& r, REAL d) { return RectF(r.X + d, r.Y + d, r.Width - 2 * d, r.Height - 2 * d); }

// 段碼：a b c d e f g（七段），g1 g2 h i j k l m（十四段的延伸，g1 取代 g）
enum Seg { S_A, S_B, S_C, S_D, S_E, S_F, S_G, S_G1, S_G2, S_H, S_I, S_J, S_K, S_L, S_M };
const int kSegNodes[15][2] = {{0, 1}, {1, 3}, {3, 5}, {4, 5}, {2, 4}, {0, 2}, {2, 3},
                              {2, 6}, {6, 3}, {0, 6}, {7, 6}, {1, 6}, {4, 6}, {8, 6}, {5, 6}};
const unsigned kMask7[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
const unsigned kMask14[10] = {0x3F, 0x406, 0xDB, 0x8F, 0xE6, 0xED, 0xFD, 0x07, 0xFF, 0xEF};
// 14 段位元 0-5 = a-f，6=g1 7=g2 8=h 9=i 10=j 11=k 12=l 13=m
const Seg kBit14[14] = {S_A, S_B, S_C, S_D, S_E, S_F, S_G1, S_G2, S_H, S_I, S_J, S_K, S_L, S_M};

enum Cap { CAP_POINT, CAP_SLANT, CAP_FLAT, CAP_ROUND };

// 單一段：cell 為字格，t 為段寬，gap 為兩端自節點內縮量
void SegPath(GraphicsPath& path, const RectF& cell, int seg, REAL t, REAL gap, Cap cap) {
    const RectF r = Inset(cell, t / 2);
    PointF a = Node(r, kSegNodes[seg][0]), b = Node(r, kSegNodes[seg][1]);
    REAL dx = b.X - a.X, dy = b.Y - a.Y;
    const REAL len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0) return;
    const REAL ux = dx / len, uy = dy / len, nx = -uy, ny = ux, h = t / 2;
    REAL trim = gap;
    if (seg == S_H || seg == S_J || seg == S_K || seg == S_M) trim = gap + 1.1f * t;  // 斜線兩端多縮
    if (len - 2 * trim < 1) trim = (len - 1) / 2;
    const REAL L = len - 2 * trim;
    a.X += ux * trim; a.Y += uy * trim;
    auto P = [&](REAL along, REAL side) { return PointF(a.X + ux * along + nx * side, a.Y + uy * along + ny * side); };
    path.StartFigure();
    if (cap == CAP_POINT) {
        const REAL e = L < t ? L / 2 : h;
        const PointF v[6] = {P(0, 0), P(e, h), P(L - e, h), P(L, 0), P(L - e, -h), P(e, -h)};
        path.AddPolygon(v, 6);
    } else if (cap == CAP_SLANT) {  // 對角兩個角做 45 度切角
        const REAL e = L < 1.2f * t ? L / 2 : 0.6f * t;
        const PointF v[6] = {P(e, h), P(L, h), P(L, e - h), P(L - e, -h), P(0, -h), P(0, h - e)};
        path.AddPolygon(v, 6);
    } else if (cap == CAP_FLAT) {
        const PointF v[4] = {P(0, h), P(L, h), P(L, -h), P(0, -h)};
        path.AddPolygon(v, 4);
    } else {
        const REAL deg = std::atan2(uy, ux) * 57.29578f;
        const PointF e = P(L, 0);
        path.AddArc(a.X - h, a.Y - h, t, t, deg + 90, 180);
        path.AddArc(e.X - h, e.Y - h, t, t, deg - 90, 180);
        path.CloseFigure();
    }
}

// 筆畫表（節點序列；'|' = 另起折線，'z' = 封閉）
const char* const kStroke[10] = {"0154z", "15", "013245", "0154|23", "023|15", "102354", "104532", "015", "0154z|23", "320154"};

enum Corner { C_SHARP, C_CHAMFER, C_ROUND };

PointF Toward(PointF from, PointF to, REAL d) {
    const REAL dx = to.X - from.X, dy = to.Y - from.Y, len = std::sqrt(dx * dx + dy * dy);
    return len > 0 ? PointF(from.X + dx / len * d, from.Y + dy / len * d) : from;
}
REAL Dist(PointF a, PointF b) { return std::sqrt((b.X - a.X) * (b.X - a.X) + (b.Y - a.Y) * (b.Y - a.Y)); }

// 單一數字的筆畫路徑；r 為已內縮的字格，rad 為轉角半徑；ends 可取回焊點位置
void StrokePath(GraphicsPath& path, const RectF& r, int digit, Corner corner, REAL rad, std::vector<PointF>* ends = nullptr) {
    const char* s = kStroke[digit];
    while (*s) {
        std::vector<PointF> v;
        bool closed = false;
        for (; *s && *s != '|'; s++) {
            if (*s == 'z') closed = true;
            else v.push_back(Node(r, *s - '0'));
        }
        if (*s == '|') s++;
        const int n = (int)v.size();
        if (n < 2) continue;
        std::vector<PointF> in(v), out(v);  // 轉角前後的切點
        for (int i = 0; i < n; i++) {
            if (corner == C_SHARP || (!closed && (i == 0 || i == n - 1))) continue;
            const PointF prev = v[(i + n - 1) % n], next = v[(i + 1) % n];
            REAL d = rad;
            const REAL d1 = Dist(v[i], prev) / 2, d2 = Dist(v[i], next) / 2;
            if (d > d1) d = d1;
            if (d > d2) d = d2;
            in[i] = Toward(v[i], prev, d);
            out[i] = Toward(v[i], next, d);
        }
        path.StartFigure();
        const int segs = closed ? n : n - 1;
        for (int i = 0; i < segs; i++) {
            const int j = (i + 1) % n;
            path.AddLine(out[i], in[j]);
            if (corner == C_ROUND && (closed || j != n - 1)) {
                const PointF c1(in[j].X + (v[j].X - in[j].X) * 2 / 3, in[j].Y + (v[j].Y - in[j].Y) * 2 / 3);
                const PointF c2(out[j].X + (v[j].X - out[j].X) * 2 / 3, out[j].Y + (v[j].Y - out[j].Y) * 2 / 3);
                path.AddBezier(in[j], c1, c2, out[j]);
            } else if (corner == C_CHAMFER && (closed || j != n - 1)) {
                path.AddLine(in[j], out[j]);
            }
        }
        if (closed) path.CloseFigure();
        if (ends) {
            ends->push_back(out[0]);
            if (!closed) ends->push_back(v[n - 1]);
        }
    }
}

// 5x7 點陣（每列 bit4 為最左欄）
const unsigned char kDots[10][7] = {
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}};

// ---------- 字型輪廓 ----------
struct FontPick { const wchar_t* name; int style; };

// 依序取第一個可用字型；十個數字的聯集外框用同一變換套到字格，字距與比例固定
struct GlyphFont {
    std::unique_ptr<FontFamily> family;
    int style = FontStyleRegular;
    RectF bounds;

    static bool Add(GraphicsPath& p, const FontFamily& f, int style, int digit) {
        const wchar_t ch = (wchar_t)(L'0' + digit);
        return p.AddString(&ch, 1, &f, style, 100.0f, PointF(0, 0), StringFormat::GenericTypographic()) == Ok;
    }
    GlyphFont(const FontPick* picks, int count) {
        for (int i = 0; i < count && !family; i++) {
            std::unique_ptr<FontFamily> f(new FontFamily(picks[i].name));
            if (f->GetLastStatus() != Ok || !f->IsAvailable()) continue;
            GraphicsPath probe(FillModeWinding);
            if (!Add(probe, *f, picks[i].style, 0)) continue;
            style = picks[i].style;
            family = std::move(f);
        }
        if (!family) family.reset(FontFamily::GenericMonospace()->Clone());
        for (int d = 0; d < 10; d++) {
            GraphicsPath p(FillModeWinding);
            Add(p, *family, style, d);
            std::unique_ptr<GraphicsPath> flat(p.Clone());
            flat->Flatten();
            RectF b;
            flat->GetBounds(&b);
            if (d == 0) bounds = b;
            else {
                const REAL l = bounds.X < b.X ? bounds.X : b.X, t = bounds.Y < b.Y ? bounds.Y : b.Y;
                const REAL r = bounds.GetRight() > b.GetRight() ? bounds.GetRight() : b.GetRight();
                const REAL bt = bounds.GetBottom() > b.GetBottom() ? bounds.GetBottom() : b.GetBottom();
                bounds = RectF(l, t, r - l, bt - t);
            }
        }
    }
    std::unique_ptr<GraphicsPath> Path(const RectF& box, int digit, bool chamfer) const {
        std::unique_ptr<GraphicsPath> p(new GraphicsPath(FillModeWinding));
        Add(*p, *family, style, digit);
        const int n = p->GetPointCount();
        if (chamfer && n > 0) {  // 每段貝茲只保留終點，得到切角
            std::vector<PointF> pts(n), np;
            std::vector<BYTE> types(n), nt;
            p->GetPathPoints(pts.data(), n);
            p->GetPathTypes(types.data(), n);
            for (int i = 0; i < n; i++) {
                if ((types[i] & PathPointTypePathTypeMask) == PathPointTypeBezier && i + 2 < n) {
                    i += 2;
                    nt.push_back((BYTE)(PathPointTypeLine | (types[i] & PathPointTypeCloseSubpath)));
                } else nt.push_back(types[i]);
                np.push_back(pts[i]);
            }
            p.reset(new GraphicsPath(np.data(), nt.data(), (INT)np.size(), FillModeWinding));
        }
        Matrix m;
        m.Translate(box.X, box.Y);
        if (bounds.Width > 0 && bounds.Height > 0) m.Scale(box.Width / bounds.Width, box.Height / bounds.Height);
        m.Translate(-bounds.X, -bounds.Y);
        p->Transform(&m);
        return p;
    }
};

// ---------- 繪圖小工具 ----------
REAL Lw(REAL w) { return w < 1.5f ? 1.5f : w; }  // 最小線寬 1.5px

void Fill(Graphics& g, const GraphicsPath& p, COLORREF c, int a = 255) {
    SolidBrush b(Col(c, a));
    g.FillPath(&b, &p);
}
void Stroke(Graphics& g, const GraphicsPath& p, COLORREF c, REAL width, int a = 255) {
    Pen pen(Col(c, a), Lw(width));
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    g.DrawPath(&pen, &p);
}
void Line(Graphics& g, COLORREF c, REAL width, REAL x1, REAL y1, REAL x2, REAL y2) {
    Pen pen(Col(c), Lw(width));
    g.DrawLine(&pen, x1, y1, x2, y2);
}
void Box(Graphics& g, COLORREF c, REAL x, REAL y, REAL w, REAL h, int a = 255) {
    SolidBrush b(Col(c, a));
    g.FillRectangle(&b, x, y, w, h);
}
void Disc(Graphics& g, COLORREF c, REAL cx, REAL cy, REAL r, int a = 255) {
    SolidBrush b(Col(c, a));
    g.FillEllipse(&b, cx - r, cy - r, 2 * r, 2 * r);
}
void Circle(Graphics& g, COLORREF c, REAL width, REAL cx, REAL cy, REAL r) {
    Pen pen(Col(c), Lw(width));
    g.DrawEllipse(&pen, cx - r, cy - r, 2 * r, 2 * r);
}
// 上下漸層（多個停駐色）
void Gradient(Graphics& g, const GraphicsPath& p, const RectF& r, const COLORREF* c, const REAL* at, int n) {
    LinearGradientBrush b(RectF(r.X, r.Y - 1, r.Width, r.Height + 2), Col(c[0]), Col(c[n - 1]), LinearGradientModeVertical);
    Color cols[4];
    for (int i = 0; i < n && i < 4; i++) cols[i] = Col(c[i]);
    b.SetInterpolationColors(cols, at, n);
    g.FillPath(&b, &p);
}
void Screws(Graphics& g, const DigitInk& k, REAL W, REAL H) {  // 四角螺絲
    const REAL r = (H < W ? H : W) * 0.045f, m = r * 1.8f;
    for (int i = 0; i < 4; i++) {
        const REAL cx = i & 1 ? W - m : m, cy = i & 2 ? H - m : m;
        Disc(g, k.Ghost(35), cx, cy, r);
        Line(g, k.Deep(50), r * 0.35f, cx - r * 0.6f, cy + r * 0.6f, cx + r * 0.6f, cy - r * 0.6f);
    }
}
void Gear(Graphics& g, COLORREF c, REAL width, REAL cx, REAL cy, REAL r, int teeth) {  // 齒輪外框
    std::vector<PointF> v;
    for (int i = 0; i < teeth * 4; i++) {
        const REAL a = 6.2831853f * i / (teeth * 4), rr = (i % 4 < 2) ? r : r * 0.82f;
        v.push_back(PointF(cx + rr * std::cos(a), cy + rr * std::sin(a)));
    }
    Pen pen(Col(c), Lw(width));
    g.DrawPolygon(&pen, v.data(), (INT)v.size());
    Circle(g, c, width, cx, cy, r * 0.4f);
}

// 點陣類的格距與原點（像素風格取整數格距）
struct DotGrid { REAL p, x0, y0; };
DotGrid MakeGrid(int style, const DigitCells& c, REAL W, REAL H) {
    DotGrid d = {c.h / 7, c.x[0], c.y};
    if (kDigitStyles[style - 1].skin == SK_PIXEL) {
        d.p = std::floor(d.p);
        if (d.p < 1) d.p = 1;
        d.x0 = std::floor((W - 39 * d.p) / 2);  // 6 字 * 5 + 2 冒號 + 7 字距 = 39 格
        d.y0 = std::floor((H - 7 * d.p) / 2);
    }
    return d;
}

RectF CellRect(const DigitCells& c, int i) { return RectF(c.x[i], c.y, c.w, c.h); }
bool IsColon(int i) { return i == 2 || i == 5; }

// ---------- 靜態層（面板與未點亮元件）----------
void DrawStatic(Graphics& g, const DigitPaint& p, const DigitInk& k, const DigitCells& c, REAL W, REAL H) {
    const DigitStyle& st = kDigitStyles[p.style - 1];
    const REAL h = c.h;
    const RectF all(0.5f, 0.5f, W - 1, H - 1);
    GraphicsPath plate;
    RoundRectPath(plate, all, st.skin == SK_PILL ? (H - 1) / 2 : p.radius);
    if (st.skin == SK_LCD) {
        const COLORREF col[2] = {k.surface, k.Deep(25)};
        const REAL at[2] = {0, 1};
        Gradient(g, plate, all, col, at, 2);
    } else Fill(g, plate, k.surface);
    g.SetClip(&plate);

    switch (st.skin) {
    case SK_BEZEL: {
        GraphicsPath in;
        const REAL m = H * 0.05f + 1;
        RoundRectPath(in, Inset(all, m), p.radius * 0.6f);
        Stroke(g, in, k.Deep(50), h * 0.02f);
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) continue;
            GraphicsPath segs;
            for (int s = 0; s < 7; s++) SegPath(segs, CellRect(c, i), s, h * 0.13f, h * 0.018f, CAP_POINT);
            Fill(g, segs, k.Ghost(7));
            Stroke(g, segs, k.Ghost(14), 1.5f);
        }
        break;
    }
    case SK_SPORT: {
        const REAL bar = H * 0.03f, m = W * 0.03f;
        Box(g, k.Ghost(55), m, H * 0.04f, W - 2 * m, bar);
        Box(g, k.Ghost(55), m, H * 0.96f - bar, W - 2 * m, bar);
        break;
    }
    case SK_BOARD:
    case SK_MARQUEE: {
        const DotGrid d = MakeGrid(p.style, c, W, H);
        const bool bulb = st.skin == SK_MARQUEE;
        const REAL r = d.p * 0.42f, m = bulb ? d.p * 0.9f : d.p * 0.2f;
        const REAL sx = d.x0 - std::floor((d.x0 - m) / d.p) * d.p, sy = d.y0 - std::floor((d.y0 - m) / d.p) * d.p;
        SolidBrush b(Col(k.Ghost(bulb ? 12 : 10)));
        for (REAL y = sy; y + d.p <= H - m + 0.5f; y += d.p)
            for (REAL x = sx; x + d.p <= W - m + 0.5f; x += d.p)
                g.FillEllipse(&b, x + d.p / 2 - r, y + d.p / 2 - r, 2 * r, 2 * r);
        if (bulb) {
            for (int i = 0; i < 2; i++) {
                GraphicsPath f;
                RoundRectPath(f, Inset(all, 2 + i * d.p * 0.35f), p.radius * 0.7f);
                Stroke(g, f, k.Ghost(30), d.p * 0.1f);
            }
        } else Screws(g, k, W, H);
        break;
    }
    case SK_HUD: {
        const REAL step = H / 60 < 3 ? 3 : H / 60;
        for (REAL y = step; y < H; y += step) Box(g, k.Ghost(5), 0, y, W, 1);
        const REAL m = H * 0.07f, len = H * 0.18f, lw = h * 0.025f;
        for (int i = 0; i < 4; i++) {
            const REAL x = i & 1 ? W - m : m, y = i & 2 ? H - m : m, dx = i & 1 ? -len : len, dy = i & 2 ? -len : len;
            Line(g, k.Ghost(60), lw, x, y, x + dx, y);
            Line(g, k.Ghost(60), lw, x, y, x, y + dy);
        }
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) continue;
            GraphicsPath segs;
            for (int s = 0; s < 14; s++) SegPath(segs, CellRect(c, i), kBit14[s], h * 0.10f, h * 0.018f, CAP_SLANT);
            Fill(g, segs, k.Ghost(7));
        }
        break;
    }
    case SK_TUBE: {
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) continue;
            const RectF cell = CellRect(c, i);
            const RectF glass(cell.X - h * 0.05f, cell.Y - h * 0.13f, cell.Width + h * 0.10f, cell.Height + h * 0.24f);
            GraphicsPath tube;
            RoundRectPath(tube, glass, glass.Width / 2.4f);
            const GraphicsState gs = g.Save();
            g.SetClip(&tube, CombineModeIntersect);
            const REAL step = h * 0.09f < 4 ? 4 : h * 0.09f;
            for (REAL x = glass.X; x < glass.GetRight(); x += step) Line(g, k.Ghost(8), 1, x, glass.Y, x, glass.GetBottom());
            for (REAL y = glass.Y; y < glass.GetBottom(); y += step) Line(g, k.Ghost(8), 1, glass.X, y, glass.GetRight(), y);
            g.Restore(gs);
            GraphicsPath eight;
            StrokePath(eight, Inset(cell, h * 0.04f), 8, C_ROUND, cell.Width * 0.45f);
            Stroke(g, eight, k.Ghost(10), h * 0.035f);
            Stroke(g, tube, k.Ghost(25), h * 0.015f);
            Line(g, k.Ghost(18), h * 0.02f, glass.X + glass.Width * 0.14f, glass.Y + glass.Height * 0.2f,
                 glass.X + glass.Width * 0.14f, glass.Y + glass.Height * 0.55f);
            Box(g, k.Ghost(30), glass.X + glass.Width * 0.2f, glass.GetBottom() - h * 0.02f, glass.Width * 0.6f, h * 0.05f);
        }
        break;
    }
    case SK_TILE: {
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) continue;
            const RectF cell = CellRect(c, i);
            GraphicsPath shadow, tile;
            RectF sr = cell;
            sr.Offset(0, h * 0.04f);
            RoundRectPath(shadow, sr, h * 0.08f);
            Fill(g, shadow, k.Deep(60), 170);
            RoundRectPath(tile, cell, h * 0.08f);
            const COLORREF col[2] = {k.surface, k.Deep(25)};
            const REAL at[2] = {0, 1};
            Gradient(g, tile, cell, col, at, 2);
            Stroke(g, tile, k.Ghost(10), 1);
            const REAL nw = h * 0.035f, nh = h * 0.10f, my = cell.Y + h / 2 - nh / 2;  // 轉軸缺口
            Box(g, k.Deep(70), cell.X - nw / 2, my, nw, nh);
            Box(g, k.Deep(70), cell.GetRight() - nw / 2, my, nw, nh);
        }
        break;
    }
    case SK_LCD: {
        GraphicsPath in;
        RoundRectPath(in, Inset(all, 2), p.radius * 0.8f);
        Stroke(g, in, k.Ghost(25), h * 0.025f);
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) continue;
            GraphicsPath segs;
            for (int s = 0; s < 7; s++) SegPath(segs, CellRect(c, i), s, h * 0.13f, h * 0.018f, CAP_POINT);
            Fill(g, segs, k.Ghost(8));
        }
        break;
    }
    case SK_PIXEL: {
        g.SetSmoothingMode(SmoothingModeNone);
        const DotGrid d = MakeGrid(p.style, c, W, H);
        const REAL u = std::floor(d.p / 2) < 1 ? 1 : std::floor(d.p / 2), m = u;
        const COLORREF col = k.Ghost(35);
        Box(g, col, m + 2 * u, m, W - 2 * m - 4 * u, u);          // 上
        Box(g, col, m + 2 * u, H - m - u, W - 2 * m - 4 * u, u);  // 下
        Box(g, col, m, m + 2 * u, u, H - 2 * m - 4 * u);          // 左
        Box(g, col, W - m - u, m + 2 * u, u, H - 2 * m - 4 * u);  // 右
        Box(g, col, m + u, m + u, u, u);                          // 四個階梯轉角
        Box(g, col, W - m - 2 * u, m + u, u, u);
        Box(g, col, m + u, H - m - 2 * u, u, u);
        Box(g, col, W - m - 2 * u, H - m - 2 * u, u, u);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        break;
    }
    case SK_DRUM: {
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) continue;
            const RectF drum(c.x[i], c.y - h * 0.17f, c.w, h * 1.34f);
            GraphicsPath d;
            RoundRectPath(d, drum, h * 0.04f);
            const COLORREF col[4] = {k.Deep(65), k.surface, k.surface, k.Deep(65)};
            const REAL at[4] = {0, 0.32f, 0.68f, 1};
            Gradient(g, d, drum, col, at, 4);
            for (int t = 1; t < 10; t++) {  // 兩側刻度
                const REAL y = drum.Y + drum.Height * t / 10;
                Line(g, k.Ghost(25), h * 0.008f, drum.X, y, drum.X + c.w * 0.08f, y);
                Line(g, k.Ghost(25), h * 0.008f, drum.GetRight() - c.w * 0.08f, y, drum.GetRight(), y);
            }
            Stroke(g, d, k.Ghost(20), h * 0.012f);
        }
        break;
    }
    case SK_WALL: {
        const COLORREF col = Mix(k.surface, k.inkPole, 6);
        const REAL bh = H / 8, bw = bh * 2.6f;
        for (int row = 0; row <= 8; row++) {
            Box(g, col, 0, row * bh, W, 1.5f);
            for (REAL x = (row & 1) ? bw / 2 : 0; x < W; x += bw) Box(g, col, x, row * bh, 1.5f, bh);
        }
        break;
    }
    case SK_PLATE: {
        const REAL band = H * 0.08f, step = band * 1.6f;
        for (REAL x = W * 0.12f; x < W * 0.88f - band; x += step) {
            Line(g, k.Ghost(18), band * 0.35f, x, H * 0.02f + band, x + band, H * 0.02f);
            Line(g, k.Ghost(18), band * 0.35f, x, H * 0.98f, x + band, H * 0.98f - band);
        }
        Screws(g, k, W, H);
        break;
    }
    case SK_PILL: {
        GraphicsPath o;
        RoundRectPath(o, Inset(all, 3), (H - 7) / 2);
        Stroke(g, o, k.Ghost(35), h * 0.02f);
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) continue;
            GraphicsPath segs;
            for (int s = 0; s < 7; s++) SegPath(segs, CellRect(c, i), s, h * 0.15f, h * 0.108f, CAP_ROUND);
            Fill(g, segs, k.Ghost(8));
        }
        break;
    }
    case SK_PCB: {
        unsigned seed = 12345;  // 固定亂數種子，走線位置固定
        auto next = [&seed]() { seed = seed * 1103515245u + 12345u; return (REAL)((seed >> 16) & 1023) / 1023.0f; };
        const REAL lw = h * 0.018f, vr = h * 0.025f;
        for (int i = 0; i < 28; i++) {
            const bool top = (i & 1) == 0;
            const REAL x = next() * W, edge = top ? 0 : H, dir = top ? 1.0f : -1.0f;
            const REAL a = (0.02f + next() * 0.06f) * H, b = (0.02f + next() * 0.04f) * H;
            const REAL sx = next() < 0.5f ? -b : b;
            const PointF v[3] = {PointF(x, edge), PointF(x, edge + dir * a), PointF(x + sx, edge + dir * (a + b))};
            Pen pen(Col(k.Ghost(14)), Lw(lw));
            g.DrawLines(&pen, v, 3);
            Circle(g, k.Ghost(14), lw, v[2].X, v[2].Y, vr);
        }
        break;
    }
    case SK_BRASS: {
        GraphicsPath in;
        RoundRectPath(in, Inset(all, H * 0.04f), p.radius * 0.8f);
        Stroke(g, in, k.Ghost(55), H * 0.035f);
        Gear(g, k.Ghost(14), h * 0.02f, W * 0.04f + h * 0.1f, H * 0.62f, h * 0.36f, 10);
        Gear(g, k.Ghost(14), h * 0.02f, W - W * 0.04f - h * 0.1f, H * 0.36f, h * 0.28f, 8);
        const REAL r = H * 0.014f < 1.5f ? 1.5f : H * 0.014f, m = H * 0.04f;
        for (int i = 0; i <= 10; i++) {
            const REAL x = W * 0.05f + W * 0.9f * i / 10;
            Disc(g, k.Ghost(80), x, m, r);
            Disc(g, k.Ghost(80), x, H - m, r);
        }
        break;
    }
    case SK_SCOPE: {
        const REAL lw = h * 0.006f;
        for (int i = 1; i < 10; i++) Line(g, k.Ghost(10), lw, W * i / 10, 0, W * i / 10, H);
        for (int i = 1; i < 6; i++) Line(g, k.Ghost(10), lw, 0, H * i / 6, W, H * i / 6);
        Line(g, k.Ghost(20), lw, W / 2, 0, W / 2, H);
        Line(g, k.Ghost(20), lw, 0, H / 2, W, H / 2);
        break;
    }
    case SK_FACET: {
        const int cols = 8, rows = 3;
        const int depth[6] = {0, 14, 30, 8, 22, 4};
        for (int y = 0; y < rows; y++)
            for (int x = 0; x < cols; x++) {
                const REAL x0 = W * x / cols, x1 = W * (x + 1) / cols, y0 = H * y / rows, y1 = H * (y + 1) / rows;
                const PointF a[3] = {PointF(x0, y0), PointF(x1, y0), PointF(x0, y1)};
                const PointF b[3] = {PointF(x1, y0), PointF(x1, y1), PointF(x0, y1)};
                SolidBrush ba(Col(k.Deep(depth[(x + y * 2) % 6]))), bb(Col(k.Deep(depth[(x * 5 + y + 3) % 6])));
                g.FillPolygon(&ba, a, 3);
                g.FillPolygon(&bb, b, 3);
            }
        break;
    }
    default: break;  // SK_FLAT：素面
    }

    g.ResetClip();
    if (st.skin != SK_PIXEL) Stroke(g, plate, p.border, 1);
}

// ---------- 點亮的數字 ----------
// 冒號的兩個點加入路徑（square = 方形，否則圓形）
void ColonPath(GraphicsPath& path, const DigitCells& c, int i, REAL s, bool square) {
    const REAL cx = c.x[i] + c.colonW / 2;
    for (int n = 1; n <= 2; n++) {
        const RectF r(cx - s / 2, c.y + c.h * n / 3 - s / 2, s, s);
        path.StartFigure();
        if (square) path.AddRectangle(r);
        else path.AddEllipse(r);
    }
}
// 筆畫類風格的冒號：極短線段配圓頭筆，與數字套用相同的發光層
void ColonStroke(GraphicsPath& path, const DigitCells& c, int i) {
    const REAL cx = c.x[i] + c.colonW / 2;
    for (int n = 1; n <= 2; n++) {
        const REAL y = c.y + c.h * n / 3;
        path.StartFigure();
        path.AddLine(cx, y, cx + 0.5f, y);
    }
}

void DrawDots(Graphics& g, const DigitPaint& p, const DigitInk& k, const DigitCells& c, REAL W, REAL H, const wchar_t* text) {
    const DigitSkin skin = kDigitStyles[p.style - 1].skin;
    const DotGrid d = MakeGrid(p.style, c, W, H);
    if (skin == SK_PIXEL) g.SetSmoothingMode(SmoothingModeNone);
    const REAL gapPx = d.p >= 6 ? 1.0f : 0.0f;
    REAL x = d.x0;
    auto dot = [&](REAL px, REAL py) {
        const REAL cx = px + d.p / 2, cy = py + d.p / 2;
        if (skin == SK_PIXEL) Box(g, k.fg, px, py, d.p - gapPx, d.p - gapPx);
        else if (skin == SK_BOARD) Disc(g, k.fg, cx, cy, d.p * 0.42f);
        else {  // 燈泡：光暈、燈體、燈心
            Disc(g, k.fg, cx, cy, d.p * 0.65f, 50);
            Disc(g, k.fg, cx, cy, d.p * 0.42f);
            Disc(g, k.Hot(55), cx, cy, d.p * 0.2f);
        }
    };
    for (int i = 0; i < 8; i++) {
        if (IsColon(i)) {
            dot(x, d.y0 + 2 * d.p);
            dot(x, d.y0 + 4 * d.p);
            x += 2 * d.p;  // 冒號一格 + 字距一格
            continue;
        }
        const int n = text[i] >= L'0' && text[i] <= L'9' ? text[i] - L'0' : 0;
        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 5; col++)
                if (kDots[n][row] & (0x10 >> col)) dot(x + col * d.p, d.y0 + row * d.p);
        x += 6 * d.p;  // 字寬五格 + 字距一格
    }
    g.SetSmoothingMode(SmoothingModeAntiAlias);
}

void DrawLit(Graphics& g, const DigitPaint& p, const DigitInk& k, const DigitCells& c, REAL W, REAL H, const wchar_t* text) {
    const DigitStyle& st = kDigitStyles[p.style - 1];
    const REAL h = c.h;
    int num[8];
    for (int i = 0; i < 8; i++) num[i] = text[i] >= L'0' && text[i] <= L'9' ? text[i] - L'0' : 0;

    switch (st.skin) {
    case SK_BOARD:
    case SK_PIXEL:
    case SK_MARQUEE:
        DrawDots(g, p, k, c, W, H, text);
        break;

    case SK_BEZEL:
    case SK_HUD:
    case SK_LCD:
    case SK_PLATE:
    case SK_PILL:
    case SK_FACET: {
        const bool fourteen = st.skin == SK_HUD;
        const REAL t = h * (st.skin == SK_HUD ? 0.10f : st.skin == SK_PLATE ? 0.20f : st.skin == SK_PILL ? 0.15f
                            : st.skin == SK_FACET ? 0.18f : 0.13f);
        const REAL gap = st.skin == SK_PLATE ? h * 0.04f - t / 2 :  // 方頭：超出節點半個段寬再扣掉間隙
                          st.skin == SK_PILL ? h * 0.108f : h * 0.018f;
        const Cap cap = st.skin == SK_HUD ? CAP_SLANT : st.skin == SK_PLATE ? CAP_FLAT : st.skin == SK_PILL ? CAP_ROUND : CAP_POINT;
        GraphicsPath lit(FillModeWinding);
        std::vector<std::pair<int, int>> facets;  // (格位, 段)
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) {
                const REAL s = c.colonW * 0.7f < t ? c.colonW * 0.7f : t;
                ColonPath(lit, c, i, s, st.skin == SK_BEZEL || st.skin == SK_LCD || st.skin == SK_PLATE);
                continue;
            }
            const unsigned mask = fourteen ? kMask14[num[i]] : kMask7[num[i]];
            for (int b = 0; b < (fourteen ? 14 : 7); b++) {
                if (!(mask & (1u << b))) continue;
                const int seg = fourteen ? kBit14[b] : b;
                SegPath(lit, CellRect(c, i), seg, t, gap, cap);
                if (st.skin == SK_FACET) facets.push_back({i, seg});
            }
        }
        if (st.skin == SK_BEZEL || st.skin == SK_HUD) Stroke(g, lit, k.fg, h * 0.04f, 40);  // 柔光
        if (st.skin == SK_LCD) {  // 偏移陰影
            std::unique_ptr<GraphicsPath> sh(lit.Clone());
            Matrix m;
            m.Translate(h * 0.025f, h * 0.025f);
            sh->Transform(&m);
            Fill(g, *sh, k.fg, 40);
        }
        const GraphicsState gs = g.Save();
        if (st.skin == SK_PLATE) {  // 鏤空切口：切過 a、g、d 段中央
            const REAL cut = h * 0.04f;
            for (int i = 0; i < 8; i++)
                if (!IsColon(i)) g.SetClip(RectF(c.x[i] + c.w / 2 - cut / 2, c.y - 1, cut, c.h + 2), CombineModeExclude);
        }
        Fill(g, lit, k.fg);
        g.Restore(gs);
        if (st.skin == SK_FACET) {  // 每段分成四個切面
            for (const auto& f : facets) {
                const RectF r = Inset(CellRect(c, f.first), t / 2);
                GraphicsPath one;
                SegPath(one, CellRect(c, f.first), f.second, t, gap, CAP_POINT);
                PointF v[6];
                if (one.GetPointCount() != 6 || one.GetPathPoints(v, 6) != Ok) continue;
                const PointF m((v[0].X + v[3].X) / 2, (v[0].Y + v[3].Y) / 2);
                const PointF f1[4] = {v[0], v[1], m, v[5]}, f2[3] = {v[1], v[2], m}, f3[4] = {v[2], v[3], v[4], m}, f4[3] = {v[4], v[5], m};
                SolidBrush b2(Col(k.Hot(15))), b3(Col(k.Hot(30))), b4(Col(k.Hot(45))), b1(Col(k.fg));
                g.FillPolygon(&b1, f1, 4);
                g.FillPolygon(&b2, f2, 3);
                g.FillPolygon(&b3, f3, 4);
                g.FillPolygon(&b4, f4, 3);
            }
        }
        break;
    }

    case SK_TUBE:
    case SK_WALL:
    case SK_PCB:
    case SK_SCOPE: {
        const bool pcb = st.skin == SK_PCB, scope = st.skin == SK_SCOPE;
        const REAL inset = pcb ? h * 0.075f : scope ? h * 0.025f : h * 0.04f;
        const Corner corner = pcb ? C_CHAMFER : scope ? C_SHARP : C_ROUND;
        GraphicsPath lit;
        std::vector<PointF> pads;
        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) {
                if (pcb) { for (int n = 1; n <= 2; n++) pads.push_back(PointF(c.x[i] + c.colonW / 2, c.y + h * n / 3)); }
                else if (!scope) ColonStroke(lit, c, i);
                continue;
            }
            StrokePath(lit, Inset(CellRect(c, i), inset), num[i], corner, c.w * (pcb ? 0.28f : 0.45f), pcb ? &pads : nullptr);
        }
        if (st.skin == SK_TUBE) {
            Stroke(g, lit, k.fg, h * 0.22f, 28);
            Stroke(g, lit, k.fg, h * 0.14f, 50);
            Stroke(g, lit, k.fg, h * 0.08f, 90);
            Stroke(g, lit, k.fg, h * 0.035f);
        } else if (st.skin == SK_WALL) {
            Stroke(g, lit, k.fg, h * 0.26f, 22);
            Stroke(g, lit, k.fg, h * 0.17f, 45);
            Stroke(g, lit, k.fg, h * 0.10f, 90);
            Stroke(g, lit, k.fg, h * 0.06f);
            Stroke(g, lit, k.Hot(60), h * 0.02f);
        } else if (pcb) {
            Stroke(g, lit, k.fg, h * 0.07f);
            for (const PointF& q : pads) {  // 焊點
                Disc(g, k.surface, q.X, q.Y, h * 0.06f);
                Circle(g, k.fg, h * 0.035f, q.X, q.Y, h * 0.06f);
            }
        } else {
            Stroke(g, lit, k.fg, h * 0.05f, 50);
            Stroke(g, lit, k.fg, h * 0.025f, 120);
            Stroke(g, lit, k.fg, h * 0.014f);
            GraphicsPath dots;  // 線體太細，冒號改用實心圓點
            for (int i : {2, 5}) ColonPath(dots, c, i, h * 0.05f < 2 ? 2 : h * 0.05f, false);
            Stroke(g, dots, k.fg, h * 0.025f, 90);
            Fill(g, dots, k.fg);
        }
        break;
    }

    default: {  // 字型輪廓類
        static const FontPick kFlat[] = {{L"Consolas", FontStyleRegular}, {L"Courier New", FontStyleRegular}};
        static const FontPick kSport[] = {{L"Bahnschrift", FontStyleBold}, {L"Consolas", FontStyleBold}, {L"Courier New", FontStyleBold}};
        static const FontPick kHeavy[] = {{L"Impact", FontStyleRegular}, {L"Arial Black", FontStyleRegular}, {L"Consolas", FontStyleBold}};
        static const FontPick kBahn[] = {{L"Bahnschrift", FontStyleBold}, {L"Consolas", FontStyleBold}};
        static const FontPick kBrass[] = {{L"Cambria", FontStyleBold}, {L"Times New Roman", FontStyleBold}, {L"Consolas", FontStyleBold}};
        static const FontPick kNarrow[] = {{L"Bahnschrift", FontStyleBold}, {L"Arial Narrow", FontStyleBold}, {L"Consolas", FontStyleBold}};
        const FontPick* picks = kFlat;
        int count = 2;
        if (st.skin == SK_SPORT) { picks = kSport; count = 3; }
        else if (st.skin == SK_TILE || st.skin == SK_DRUM) { picks = kBahn; count = 2; }
        else if (st.skin == SK_BRASS) { picks = kBrass; count = 3; }
        else if (p.style == 9) { picks = kHeavy; count = 3; }
        else if (p.style == 18) { picks = kNarrow; count = 3; }
        const GlyphFont font(picks, count);

        for (int i = 0; i < 8; i++) {
            if (IsColon(i)) {
                const REAL s = c.colonW * 0.6f < h * 0.14f ? c.colonW * 0.6f : h * 0.14f;
                GraphicsPath dots;
                ColonPath(dots, c, i, s, st.skin != SK_DRUM && st.skin != SK_TILE && st.skin != SK_BRASS);
                Fill(g, dots, k.fg);
                continue;
            }
            const RectF cell = CellRect(c, i);
            if (st.skin == SK_TILE) {
                Fill(g, *font.Path(Inset(cell, cell.Width * 0.15f), num[i], false), k.fg);
                const REAL fold = h * 0.012f < 1 ? 1 : h * 0.012f;
                Box(g, k.Deep(70), cell.X, cell.Y + h / 2 - fold / 2, cell.Width, fold);
            } else if (st.skin == SK_DRUM) {
                const RectF drum(cell.X, c.y - h * 0.17f, cell.Width, h * 1.34f);
                const REAL gh = drum.Height * 0.6f;
                const RectF box(cell.X + cell.Width * 0.14f, drum.Y + (drum.Height - gh) / 2, cell.Width * 0.72f, gh);
                const GraphicsState gs = g.Save();
                g.SetClip(drum, CombineModeIntersect);
                for (int dir = -1; dir <= 1; dir += 2) {  // 上下相鄰數字
                    RectF nb = box;
                    nb.Offset(0, dir * gh * 1.07f);
                    Fill(g, *font.Path(nb, (num[i] + dir + 10) % 10, false), k.Ghost(30));
                }
                Fill(g, *font.Path(box, num[i], false), k.fg);
                g.Restore(gs);
            } else {
                const auto glyph = font.Path(cell, num[i], st.skin == SK_SPORT);
                if (st.skin == SK_BRASS) {
                    Stroke(g, *glyph, k.Deep(60), h * 0.045f);
                    const COLORREF col[3] = {k.fg, k.Hot(45), k.fg};
                    const REAL at[3] = {0, 0.5f, 1};
                    Gradient(g, *glyph, cell, col, at, 3);
                } else Fill(g, *glyph, k.fg);
            }
        }
        break;
    }
    }
}

// ---------- 靜態層快取 ----------
struct LayerKey {
    int style, w, h;
    COLORREF fg, surface, card, border;
    float radius;
    bool operator==(const LayerKey& o) const {
        return style == o.style && w == o.w && h == o.h && fg == o.fg && surface == o.surface && card == o.card &&
               border == o.border && radius == o.radius;
    }
};
std::unique_ptr<Bitmap> g_layer;
LayerKey g_key = {};

}  // namespace

void DigitReleaseCache() {
    g_layer.reset();
    g_key = LayerKey();
}

void DrawDigits(Graphics& g, const DigitPaint& p, const wchar_t* text) {
    if (p.style < 1 || p.style > kDigitStyleCount || !text || wcslen(text) != 8) return;
    if (p.area.Width < 40 || p.area.Height < 16) return;
    const DigitStyle& st = kDigitStyles[p.style - 1];
    const int w = (int)p.area.Width, h = (int)p.area.Height;
    const REAL W = (REAL)w, H = (REAL)h;
    const DigitInk k = MakeInk(p.fg, p.surface);
    const DigitCells c = DigitLayout(0, 0, W, H, st.aspect, st.gap, st.colon);

    const LayerKey key = {p.style, w, h, p.fg, p.surface, p.card, p.border, p.radius};
    if (!g_layer || !(key == g_key)) {
        g_layer.reset(new Bitmap(w, h, PixelFormat32bppRGB));
        if (g_layer->GetLastStatus() != Ok) { g_layer.reset(); return; }
        Graphics lg(g_layer.get());
        lg.SetSmoothingMode(SmoothingModeAntiAlias);
        lg.Clear(Col(p.card));  // 先鋪卡片色，圓角才能融合
        DrawStatic(lg, p, k, c, W, H);
        g_key = key;
    }

    const GraphicsState gs = g.Save();
    g.SetClip(p.area);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetCompositingMode(CompositingModeSourceCopy);
    g.SetInterpolationMode(InterpolationModeNearestNeighbor);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.DrawImage(g_layer.get(), RectF(p.area.X, p.area.Y, W, H), 0, 0, W, H, UnitPixel);  // 指定來源矩形，避免依 DPI 縮放
    g.SetCompositingMode(CompositingModeSourceOver);
    g.SetPixelOffsetMode(PixelOffsetModeDefault);
    g.TranslateTransform(p.area.X, p.area.Y);
    DrawLit(g, p, k, c, W, H, text);
    g.Restore(gs);
}
