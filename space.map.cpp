// Раскладка плиток и рисование колец.
#include "space.h"

static u32* canvas; static int cw, ch; static Look look;

// ---------- Цвет ----------
static int tint(int n) {  // у папки цвет самого большого файла внутри
    while (nodes[n].type == DIR && nodes[n].child >= 0) n = nodes[n].child;
    return look.byAge ? AGE[age_of(nodes[n].day)].color : TYPE[nodes[n].type].color;
}
static bool dimmed(int n) { if (look.focus < 0) return false; while (nodes[n].type == DIR && nodes[n].child >= 0) n = nodes[n].child; return (look.byAge ? age_of(nodes[n].day) : (int)nodes[n].type) != look.focus; }

// ---------- Плитки ----------
Tile tiles[MAX_TILES], ghosts[MAX_TILES]; int tileCount, ghostCount;
struct Slot { int node, more; float area; u64 size; u8 group; };
static Slot slots[MAX_TILES * 2]; static int slotTop; static bool ages;

static float worst(float sum, float biggest, float smallest, float side) { const float s2 = sum * sum, w2 = side * side; return max(w2 * biggest / s2, s2 / (w2 * smallest)); }
static void weigh_mix(int n, u64* sums) { if (nodes[n].type != DIR) { sums[ages ? age_of(nodes[n].day) : (int)nodes[n].type] += nodes[n].size; return; } for (int c = nodes[n].child; c >= 0; c = nodes[c].next) weigh_mix(c, sums); }
static void fill(int dir, Rect area, int depth);

static void place(const Slot& s, Rect r, int depth) {
    r = r.inset(depth ? 1.5f : 2.5f); if (r.w < 9 || r.h < 9 || tileCount >= MAX_TILES) return;
    Tile& t = tiles[tileCount++]; t = {}; t.node = s.node; t.more = s.more; t.size = s.size; t.group = s.group; t.r = t.from = r; t.depth = (u8)depth; t.kind = s.more ? REST : nodes[s.node].type == DIR ? FOLD : SINGLE;
    if (t.kind != FOLD) return;
    const float head = depth ? 26.f : 32, pad = depth ? 4.f : 5; const Rect in = {r.x + pad, r.y + head, r.w - 2 * pad, r.h - head - pad}; const int first = nodes[s.node].child;
    // Раскрываем папку, только если внутри будет что разглядеть.
    if (!nodes[s.node].mark && depth < 3 && in.w > (depth ? 104 : 84) && in.h > (depth ? 56 : 44) && first >= 0 && nodes[s.node].size && in.w * in.h * (float)((double)nodes[first].size / (double)nodes[s.node].size) > 700) { t.kind = OPEN; fill(s.node, in, depth + 1); return; }
    u64 sums[12] = {}; weigh_mix(s.node, sums); for (int i = 0; i < 12; i++) t.mix[i] = (u8)(s.size ? (double)sums[i] * 100 / (double)s.size + .5 : 0);
}
static void fill(int dir, Rect area, int depth) {
    if (area.w < 6 || area.h < 6 || !nodes[dir].size) return;
    const int from = slotTop; const double per = area.w * area.h / (double)nodes[dir].size;
    const auto take = [&](float least) {
        slotTop = from; u64 rest = 0; int more = 0, kinds = 0, last = -1, c = nodes[dir].child;
        for (; c >= 0 && (float)((double)nodes[c].size * per) >= least && slotTop < MAX_TILES * 2 - 2; c = nodes[c].next) slots[slotTop++] = {c, 0, (float)((double)nodes[c].size * per), nodes[c].size, 0};
        // Мелочь собираем по типам: «ещё 1300 картинок» понятнее, чем просто «ещё 1300».
        u64 sums[32] = {}; int counts[32] = {};
        for (; c >= 0; c = nodes[c].next) if (nodes[c].size) { const int g = nodes[c].type == DIR ? 1 : ages ? 20 + age_of(nodes[c].day) : 1 + (int)nodes[c].type; sums[g] += nodes[c].size; counts[g]++; kinds++; last = c; }
        if (!kinds) return;
        const auto add = [&](Slot s) { int i = slotTop++; for (; i > from && slots[i - 1].area < s.area; i--) slots[i] = slots[i - 1]; slots[i] = s; };
        if (kinds == 1) { add({last, 0, max(least * .6f, (float)((double)nodes[last].size * per)), nodes[last].size, 0}); return; }
        int left = 0, one = 0;
        for (int g = 1; g < 32; g++) if (counts[g]) { if ((float)((double)sums[g] * per) >= least * 2 && slotTop < MAX_TILES * 2 - 4) add({dir, counts[g], (float)((double)sums[g] * per), sums[g], (u8)g}); else { rest += sums[g]; more += counts[g]; left++; one = g; } }
        if (more) add({dir, more, max(least * 1.4f, (float)((double)rest * per)), rest, (u8)(left == 1 ? one : 0)});
    };
    take(680); if (slotTop - from <= 2 && slots[from].more) take(240);  // тысяча одинаковых фотографий: плитки помельче, зато видно каждую
    float sum = 0; for (int i = from; i < slotTop; i++) sum += slots[i].area;
    const float fit = area.w * area.h / sum; for (int i = from; i < slotTop; i++) slots[i].area *= fit;
    // Набираем ряд, пока прямоугольники становятся квадратнее.
    const int end = slotTop; Rect r = area;
    for (int n = from; n < end && r.w > 1 && r.h > 1;) {
        const float side = min(r.w, r.h); float row = 0, best = 1e30f; int m = n;
        for (; m < end; m++) { const float now = worst(row + slots[m].area, slots[n].area, slots[m].area, side); if (now > best) break; best = now; row += slots[m].area; }
        const bool wide = r.w >= r.h; const float thick = min(row / side, max(r.w, r.h)); float at = 0;
        for (; n < m; n++) { const float part = slots[n].area / row * side; place(slots[n], wide ? Rect{r.x, r.y + at, thick, part} : Rect{r.x + at, r.y, part, thick}, depth); at += part; }
        if (wide) { r.x += thick; r.w -= thick; } else { r.y += thick; r.h -= thick; }
    }
    slotTop = from;
}
void layout_tiles(int root, float w, float h, bool byAge) { ages = byAge; tileCount = slotTop = 0; if (nodes[root].type == DIR) fill(root, {-2.5f, -2.5f, w + 5, h + 5}, 0); }
int find_tile(float x, float y) { for (int i = tileCount - 1; i >= 0; i--) if (tiles[i].r.has(x, y)) return i; return -1; }

// ---------- Кольца ----------
static const int RINGS = 5, STEPS = 8192;
static int wheel[RINGS][STEPS];          // какой узел под этим углом
static u32 paintOf[RINGS][STEPS];
static int ringsUsed = RINGS;            // неглубокой папке хватит пары толстых колец
struct Dial { float cx, cy, hole, thick; };
static Dial dial(int w, int h) { const float r = min((float)w, (float)h) / 2 - 6; return {(float)w / 2, (float)h / 2, r * .3f, r * .7f / (float)max(3, ringsUsed)}; }

static void spread(int parent, float from, float to, int ring) {
    if (ring >= RINGS || !nodes[parent].size) return;
    float at = from; ringsUsed = max(ringsUsed, ring + 1);
    for (int c = nodes[parent].child; c >= 0; c = nodes[c].next) {
        const float part = (to - from) * (float)((double)nodes[c].size / (double)nodes[parent].size), next = at + part;
        if (part * STEPS < 3) break;  // дальше одна мелочь, она останется серой
        nodes[c].x = at; nodes[c].w = part; nodes[c].y = (float)ring;
        const int hex = tint(c); const float k = (nodes[c].mark ? .2f : dimmed(c) ? .24f : 1) * (nodes[c].type == DIR ? .92f - (float)ring * .07f : 1.04f - (float)ring * .05f);
        const u32 color = (u32)min(255.f, (float)(hex >> 16) * k) | (u32)min(255.f, (float)(hex >> 8 & 255) * k) << 8 | (u32)min(255.f, (float)(hex & 255) * k) << 16;
        for (int i = (int)(at * STEPS); i < min(STEPS, (int)(next * STEPS)); i++) { wheel[ring][i] = c; paintOf[ring][i] = color; }
        if (nodes[c].type == DIR && !nodes[c].mark) spread(c, at, next, ring + 1);
        at = next;
    }
    for (int i = (int)(at * STEPS); i < min(STEPS, (int)(to * STEPS)); i++) { wheel[ring][i] = parent; paintOf[ring][i] = 0x3a332d; }
}
void draw_rings(u32* pixels, int w, int h, int root, Look how) {
    canvas = pixels; cw = w; ch = h; look = how;
    for (int i = 0; i < w * h; i++) canvas[i] = 0xff1b1714;
    for (int i = 0; i < count; i++) nodes[i].w = 0;  // старые координаты не должны ловить мышь
    for (auto& ring : wheel) for (int& n : ring) n = -1;
    ringsUsed = 1; if (nodes[root].type == DIR) spread(root, 0, 1, 0);
    const Dial d = dial(w, h); const float far = d.hole + d.thick * RINGS;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const float px = (float)x + .5f - d.cx, py = (float)y + .5f - d.cy, near = px * px + py * py;
        if (near > (far + 2) * (far + 2) || near < (d.hole - 2) * (d.hole - 2)) continue;
        int r = 0, g = 0, b = 0;
        for (int s = 0; s < 4; s++) {  // четыре пробы на точку, чтобы края были гладкими
            const float sx = px + (s & 1 ? .25f : -.25f), sy = py + (s & 2 ? .25f : -.25f), dist = __builtin_sqrtf(sx * sx + sy * sy), pos = (dist - d.hole) / d.thick;
            u32 c = 0x1b1714;
            if (pos >= 0 && pos < RINGS && (pos - (float)(int)pos) * d.thick > 1.2f) {
                float turn = arctan(sx, -sy) / (2 * PI); if (turn >= 1) turn = 0;  // ноль сверху, дальше по часовой
                const int i = (int)(turn * STEPS), n = wheel[(int)pos][i];
                if (n >= 0) { const float edge = min(turn - nodes[n].x, nodes[n].x + nodes[n].w - turn) * 2 * PI * dist; if (paintOf[(int)pos][i] == 0x3a332d || edge > min(.7f, nodes[n].w * dist)) c = paintOf[(int)pos][i]; }
            }
            r += (int)(c & 255); g += (int)(c >> 8 & 255); b += (int)(c >> 16 & 255);
        }
        canvas[y * w + x] = (u32)(r / 4) | (u32)(g / 4) << 8 | (u32)(b / 4) << 16 | 0xff000000u;
    }
}
int find_rings(int root, float x, float y, int w, int h) {
    const Dial d = dial(w, h); const float px = x - d.cx, py = y - d.cy, dist = __builtin_sqrtf(px * px + py * py), pos = (dist - d.hole) / d.thick;
    if (pos < 0) return root;
    if (pos >= RINGS) return -1;
    return wheel[(int)pos][min(STEPS - 1, (int)(arctan(px, -py) / (2 * PI) * STEPS))];
}
void ring_shape(int n, int root, int w, int h, float& a0, float& a1, float& r0, float& r1) {
    const Dial d = dial(w, h);
    if (n == root) { a0 = 0; a1 = 2 * PI; r0 = 0; r1 = d.hole; return; }
    a0 = nodes[n].x * 2 * PI; a1 = (nodes[n].x + nodes[n].w) * 2 * PI; r0 = d.hole + d.thick * nodes[n].y; r1 = r0 + d.thick;
}
