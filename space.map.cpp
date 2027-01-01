// Раскладка плиток и рисование колец.
#include "space.h"

// ---------- Плитки ----------
Tile tiles[MAX_TILES], ghosts[MAX_TILES]; int tileCount, ghostCount;
struct Slot { int node, more; u64 size; float area; Rect r; Kind kind; u8 group; };
static Slot slots[MAX_TILES * 2]; static int slotTop; static Look look;
// Самая маленькая плитка: что мельче, собирается в «ещё столько-то». До третьей ступени подробности плитка вмещает имя, дальше мелкие файлы видны цветом и значком.
static struct { float area, wide, tall, bonus; } least; static const float GAP = 1.5f;
static void sharpen(float w, float h) {
    static const float SIDE[DETAILS] = {71, 57, 45.825757f, 37, 31, 25.5f, 21}; const int d = clamp(look.detail, 1, DETAILS); float side = SIDE[d - 1]; while (side * side < w * h / (MAX_TILES - 100)) side += .5f;  // на огромном экране плиток тоже не тысячи
    const float k = min(1.f, side / SIDE[2]); least = {side * side, 56 * k, 25 * k, max(0.f, (float)(d - 3) / (DETAILS - 3))};
}

static float worst(float sum, float biggest, float smallest, float side) { const float s2 = sum * sum, w2 = side * side; return max(w2 * biggest / s2, s2 / (w2 * smallest)); }
// Что лежит в папке: крупное по убыванию и суммы мелочи. Мелочь собираем по видам: «ещё 1300 картинок» понятнее, чем просто «ещё 1300».
struct Pick { int node, group; u64 size; }; static Pick picks[MAX_TILES * 2]; static int pickTop;
struct Small { u64 sum[32]; int count[32], last[32]; };
static int group_of(int n) { return nodes[n].kin >= 0 ? 1 : look.byAge ? 20 + age_of(nodes[n].day) : 1 + (int)nodes[n].type; }
static void sweep(int dir, double per, Small& small) {
    small = {}; const int from = pickTop;
    for (int c = nodes[dir].child; c >= 0; c = nodes[c].next) {
        const u64 s = weight(c); if (!s) continue;
        const int g = group_of(c); if ((float)((double)s * per) < least.area || pickTop >= MAX_TILES * 2) { small.sum[g] += s; small.count[g]++; small.last[g] = c; continue; }
        int i = pickTop++; for (; i > from && picks[i - 1].size < s; i--) picks[i] = picks[i - 1]; picks[i] = {c, g, s};
    }
}
static void lay(int node, int more, u64 size, float area, Kind kind, int group) { if (slotTop < MAX_TILES * 2) slots[slotTop++] = {node, more, size, area, {}, kind, (u8)group}; }
// Первые named крупных показываем по имени, остальное уходит в мелочь. Сначала имена, потом мелочь, в самом конце место без файлов.
static void gather(int dir, const Pick* big, int named, int all, const Small& tiny, double per, bool top) {
    Small small = tiny; const float enough = max(least.area, named ? (float)((double)big[named - 1].size * per) * .8f : 0.f) * 1.3f;
    for (int i = 0; i < named; i++) lay(big[i].node, 0, big[i].size, (float)((double)big[i].size * per), nodes[big[i].node].kin >= 0 ? SHUT : SINGLE, 0);
    for (int i = named; i < all; i++) { const int g = big[i].group; small.sum[g] += big[i].size; small.count[g]++; small.last[g] = big[i].node; }
    u64 rest = 0; int more = 0, left = 0, one = 0; const int start = slotTop;
    for (int g = 1; g < 32; g++) if (small.count[g]) {
        const float area = (float)((double)small.sum[g] * per); if (area < enough || small.count[g] < 2) { rest += small.sum[g]; more += small.count[g]; left++; one = g; continue; }
        lay(dir, small.count[g], small.sum[g], area, REST, g); for (int i = slotTop - 1; i > start && slots[i - 1].area < slots[i].area; i--) swap(slots[i - 1], slots[i]);
    }
    // Совсем крошечный остаток не рисуем, он есть в списке: места ему всё равно нет.
    if (const float area = (float)((double)rest * per); more && (area > least.area * .22f || !slotTop)) {
        if (more == 1) lay(small.last[one], 0, rest, max(least.area, area), nodes[small.last[one]].kin >= 0 ? SHUT : SINGLE, 0);
        else lay(dir, more, rest, max(least.area * 1.1f, area), REST, left == 1 ? one : 0);
    }
    if (top && look.hidden) if (const float area = (float)((double)look.hidden * per); area >= least.area) lay(dir, 0, look.hidden, area, HIDDEN, 0);
}
// Насколько имя поместится в плитку такой ширины: 1 целиком. Шрифтов раскладка не знает, поэтому считает буквы, расширение не в счёт.
static float legible(int n, float w) {
    const char* s = name_of(n); int letters = 0, dot = 0; for (; *s; s++) if (((u8)*s & 0xc0) != 0x80) { if (*s == '.') dot = letters; letters++; }
    if (dot && letters - dot < 7) letters = dot;
    return clamp(w / ((float)min(letters, 20) * 6.6f + 12), .2f, 1.f);
}
// Набираем ряд, пока прямоугольники становятся квадратнее. Возвращает, какая часть места рассказывает о себе по имени.
static float squarify(int from, Rect area) {
    float sum = 0; for (int i = from; i < slotTop; i++) sum += slots[i].area;
    const float fit = area.w * area.h / sum; for (int i = from; i < slotTop; i++) slots[i].area *= fit;
    float told = 0; Rect r = area;
    for (int n = from; n < slotTop;) {
        const float side = max(1.f, min(r.w, r.h)); float row = 0, best = 1e30f, big = 0, small = 1e30f; int m = n;
        for (; m < slotTop; m++) { const float a = slots[m].area, b = max(big, a), l = min(small, a), now = worst(row + a, b, l, side); if (now > best) break; best = now; row += a; big = b; small = l; }
        const bool wide = r.w >= r.h; const float thick = min(row / side, max(r.w, r.h)); float at = 0;
        for (; n < m; n++) {
            Slot& s = slots[n]; const float share = s.area / row * side; Rect& to = s.r; to = wide ? Rect{r.x, r.y + at, thick, share} : Rect{r.x + at, r.y, share, thick}; at += share;
            if (s.kind >= FREE) continue;
            const bool fits = to.w >= least.wide && to.h >= least.tall; if (s.kind == REST) { if (!fits) told -= s.area * .5f; } else told += s.area * (fits ? lerp(legible(s.node, to.w), 1, least.bonus) : -.6f);
        }
        if (wide) { r.x += thick; r.w = max(0.f, r.w - thick); } else { r.y += thick; r.h = max(0.f, r.h - thick); }
    }
    return told / (area.w * area.h);
}
// Папка, где лежит ровно одна большая папка: рамка в рамке ничего не добавляет, показываем их одной цепочкой. Остальное в ней слишком мало, чтобы попасть на карту.
static int chain_end(int n, float area) {
    for (int deep = 0; deep < 14; deep++) {
        int big = -1; u64 most = 0; const u64 all = weight(n); for (int c = nodes[n].child; c >= 0; c = nodes[c].next) if (const u64 s = weight(c); s > most) { most = s; big = c; }
        if (big < 0 || nodes[big].kin < 0 || nodes[big].mark == PILED || fold[nodes[big].kin] & BY_HAND_SHUT || (double)(all - min(all, most)) / (double)all * area > least.area * .6f) break;
        n = big;
    }
    return n;
}
static bool roomy(const Rect& r, int depth) { float room = least.area * 30.5f; for (int i = look.detail; i < depth; i++) room *= 1.7f; return r.w * r.h >= room; }  // большая папка раскрыта, даже если она глубже заданного: пустое поле ничего не говорит
static bool fill(int dir, Rect area, int depth, bool force);
static void settle(const Slot& s, int depth) {
    const Rect r = s.r.inset(depth ? GAP : 2.5f); if (r.w < 9 || r.h < 9 || tileCount >= MAX_TILES) return;
    const int me = tileCount++; Tile& t = tiles[me]; t = {}; t.node = t.inner = s.node; t.more = s.more; t.size = s.size; t.group = s.group; t.r = t.from = r; t.depth = (u8)depth; t.kind = s.kind;
    if (t.kind != SHUT || nodes[s.node].mark == PILED) return;
    const u8 hand = fold[nodes[s.node].kin]; if (hand & BY_HAND_SHUT || (depth >= look.detail && !(hand & BY_HAND_OPEN) && !(look.detail > 1 && roomy(r, depth))) || depth > 30) return;
    const float head = depth ? 26.f : 32, pad = depth ? 4.f : 5; const Rect in = {r.x + pad, r.y + head, r.w - 2 * pad, r.h - head - pad};
    if (hand & BY_HAND_OPEN ? in.w < 62 || in.h < 30 : in.w < least.wide * 1.7f || in.h < least.tall * 1.35f) return;
    t.kind = OPEN; t.inner = chain_end(s.node, in.w * in.h); if (!fill(t.inner, in, depth + 1, hand & BY_HAND_OPEN)) { tiles[me].kind = SHUT; tiles[me].inner = s.node; }
}
static bool fill(int dir, Rect area, int depth, bool force) {
    const u64 all = weight(dir) + (depth ? 0 : look.hidden); if (area.w < 30 || area.h < 20 || !all) return false;
    const double per = area.w * area.h / (double)all; const int from = slotTop, first = pickTop; Small small; sweep(dir, per, small); const Pick* big = picks + first; const int found = pickTop - first;
    if (!found && depth && !force) return false;  // внутри одна мелочь, закрытая папка расскажет о ней понятнее
    // Пробуем показать всё крупное, потом чуть меньше: лучшая та раскладка, где больше места подписано. Чем меньше имён, тем они крупнее.
    int best = found; float most = -1e9f;
    for (int named = found, tries = 0; named >= 0 && tries < 26; named -= max(1, named / 9), tries++) {
        slotTop = from; gather(dir, big, named, found, small, per, !depth); if (slotTop == from) continue;
        const float told = squarify(from, area); if (told > most + .004f) { most = told; best = named; }
        if (told > .97f) break;
    }
    slotTop = from; if (!best && depth && !force) { pickTop = first; return false; }
    gather(dir, big, best, found, small, per, !depth); pickTop = first; if (slotTop == from) return false;
    squarify(from, area); const int end = slotTop; for (int i = from; i < end; i++) { const Slot s = slots[i]; settle(s, depth); slotTop = end; }
    slotTop = from; return true;
}
void layout_tiles(int root, float w, float h, const Look& how) { look = how; sharpen(w, h); tileCount = slotTop = pickTop = 0; if (nodes[root].kin < 0) return;
    Rect files = {-2.5f, -2.5f, w + 5, h + 5}, empty = files;  // свободное место стоит отдельным полем сбоку или снизу, файлы занимают остальное
    if (look.free) {
        const float part = clamp((float)((double)(weight(root) + look.hidden) / (double)(weight(root) + look.hidden + look.free)), .14f, .94f); const auto odd = [](float a, float b) { return max(a, b) / max(1.f, min(a, b)); };
        if (odd(files.w * part, files.h) < odd(files.w, files.h * part)) { files.w *= part; empty.x += files.w; empty.w -= files.w; } else { files.h *= part; empty.y += files.h; empty.h -= files.h; }
    }
    fill(root, files, 0, true); if (look.free && tileCount < MAX_TILES) { Tile& t = tiles[tileCount++]; t = {}; t.node = t.inner = root; t.size = look.free; t.kind = FREE; t.r = t.from = empty.inset(2.5f); }
}
int find_tile(float x, float y) { for (int i = tileCount - 1; i >= 0; i--) if (tiles[i].r.has(x, y)) return i; return -1; }

// ---------- Кольца ----------
static const int RINGS = 5, STEPS = 8192;
struct Arc { int node; float from, part; int ring; }; static Arc arcs[16384]; static int arcCount;
static int wheel[RINGS][STEPS];          // какая дуга под этим углом, -1 пусто, -2 неразличимая мелочь
static u32 paintOf[RINGS][STEPS]; static bool ages; static u16 calmOf[RINGS][STEPS];  // сколько шагов до ближайшей границы дуги
static int ringsUsed = RINGS;            // неглубокой папке хватит пары толстых колец
struct Dial { float cx, cy, hole, thick; };
static Dial dial(int w, int h) { const float r = min((float)w, (float)h) / 2 - 6; return {(float)w / 2, (float)h / 2, r * .3f, r * .7f / (float)max(3, ringsUsed)}; }
static const u32 DUST = 0x3a332d, VOID = 0x1b1714;  // порядок байтов: синий старший

static int tint(int n) {  // у папки цвет того, чего в ней больше всего
    if (nodes[n].kin < 0) return ages ? AGE[age_of(nodes[n].day)].color : TYPE[nodes[n].type].color;
    const Mix& m = mix_of(n); int best = ages ? 0 : 1; for (int i = best; i < (ages ? AGES : (int)TYPES); i++) if ((ages ? m.age[i] > m.age[best] : m.type[i] > m.type[best])) best = i;
    return ages ? AGE[best].color : TYPE[best].color;
}
static void spread(int parent, float from, float to, int ring) {
    const u64 whole_ = weight(parent); if (ring >= RINGS || !whole_) return;
    struct Kid { int node; u64 size; }; static Kid pool[RINGS * (STEPS / 3 + 1)]; Kid* kids = pool + ring * (STEPS / 3 + 1); int n = 0;
    const double per = (double)(to - from) / (double)whole_; u64 drawn = 0;
    for (int c = nodes[parent].child; c >= 0; c = nodes[c].next) { const u64 s = weight(c); if (!s || (double)s * per * STEPS < 3 || n > STEPS / 3) continue; int i = n++; for (; i > 0 && kids[i - 1].size < s; i--) kids[i] = kids[i - 1]; kids[i] = {c, s}; }
    ringsUsed = max(ringsUsed, ring + 1); float at = from;
    for (int i = 0; i < n; i++) {
        const int c = kids[i].node; const float share = (float)((double)kids[i].size * per), next = min(to, at + share); drawn += kids[i].size; if (arcCount >= 16384) break;
        const int id = arcCount++; arcs[id] = {c, at, share, ring};
        const int hex = tint(c); const float k = (nodes[c].mark == PILED ? .2f : 1) * (nodes[c].kin >= 0 ? .92f - (float)ring * .07f : 1.04f - (float)ring * .05f);
        const u32 color = (u32)min(255.f, (float)(hex >> 16) * k) | (u32)min(255.f, (float)(hex >> 8 & 255) * k) << 8 | (u32)min(255.f, (float)(hex & 255) * k) << 16;
        for (int s = (int)(at * STEPS); s < min(STEPS, (int)(next * STEPS)); s++) { wheel[ring][s] = id; paintOf[ring][s] = color; }
        if (nodes[c].kin >= 0 && nodes[c].mark != PILED) spread(c, at, next, ring + 1);
        at = next;
    }
    if (drawn < whole_) for (int s = (int)(at * STEPS); s < min(STEPS, (int)(to * STEPS)); s++) { wheel[ring][s] = -2; paintOf[ring][s] = DUST; }
}
// Цвет в точке. alone: до кромок дальше пикселя, соседние пробы дали бы то же самое.
static u32 probe(const Dial& d, float dist, float turn, bool& alone) {
    const float pos = (dist - d.hole) / d.thick; alone = false; if (pos < 0 || pos >= RINGS) return VOID;
    const int ring = (int)pos; const float deep = (pos - (float)ring) * d.thick; if (deep <= 1.2f) return VOID;
    if (turn < 0) turn += 1;
    if (turn >= 1) turn -= 1;
    const int i = (int)(turn * STEPS), n = wheel[ring][i]; alone = deep > 1.7f && deep < d.thick - .5f && (float)calmOf[ring][i] * dist > 1.3f * STEPS / (2 * PI);
    if (n == -2) return DUST;
    if (n < 0) return VOID;
    const Arc& a = arcs[n]; return min(turn - a.from, a.from + a.part - turn) * 2 * PI * dist > min(.7f, a.part * dist) ? paintOf[ring][i] : VOID;
}
void draw_rings(u32* pixels, int w, int h, int root, bool byAge) {
    ages = byAge; for (int i = 0; i < w * h; i++) pixels[i] = 0xff000000u | VOID;
    for (auto& ring : wheel) for (int& n : ring) n = -1;
    arcCount = 0; ringsUsed = 1; if (nodes[root].kin >= 0) spread(root, 0, 1, 0);
    for (int ring = 0; ring < RINGS; ring++) for (int i = 0; i < STEPS;) { int e = i + 1; while (e < STEPS && wheel[ring][e] == wheel[ring][i]) e++; for (int k = i; k < e; k++) calmOf[ring][k] = (u16)min(k - i, e - 1 - k); i = e; }
    const Dial d = dial(w, h); const float far = d.hole + d.thick * (float)ringsUsed;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const float px = (float)x + .5f - d.cx, py = (float)y + .5f - d.cy, near = px * px + py * py;
        if (near > (far + 2) * (far + 2) || near < (d.hole - 2) * (d.hole - 2)) continue;
        const float dist = __builtin_sqrtf(near), turn = arctan(px, -py) / (2 * PI);  // ноль сверху, дальше по часовой
        bool alone; if (const u32 c = probe(d, dist, turn, alone); alone) { pixels[y * w + x] = c | 0xff000000u; continue; }
        // У кромок четыре пробы, чтобы края были гладкими. Сдвиг на четверть пикселя считается по касательной: корень и угол уже известны.
        int r = 0, g = 0, b = 0; const float out = .25f / max(1.f, dist), around = out / max(1.f, dist) / (2 * PI);
        for (int s = 0; s < 4; s++) { const float sx = s & 1 ? 1.f : -1.f, sy = s & 2 ? 1.f : -1.f; const u32 c = probe(d, dist + (px * sx + py * sy) * out, turn + (px * sy - py * sx) * around, alone); r += (int)(c & 255); g += (int)(c >> 8 & 255); b += (int)(c >> 16 & 255); }
        pixels[y * w + x] = (u32)(r / 4) | (u32)(g / 4) << 8 | (u32)(b / 4) << 16 | 0xff000000u;
    }
}
int find_rings(int root, float x, float y, int w, int h) {
    const Dial d = dial(w, h); const float px = x - d.cx, py = y - d.cy, dist = __builtin_sqrtf(px * px + py * py), pos = (dist - d.hole) / d.thick;
    if (pos < 0) return root;
    if (pos >= RINGS) return -1;
    const int n = wheel[(int)pos][min(STEPS - 1, (int)(arctan(px, -py) / (2 * PI) * STEPS))]; return n >= 0 ? arcs[n].node : -1;
}
bool ring_shape(int n, int root, int w, int h, float& a0, float& a1, float& r0, float& r1) {
    const Dial d = dial(w, h);
    if (n == root) { a0 = 0; a1 = 2 * PI; r0 = 0; r1 = d.hole; return true; }
    for (int i = 0; i < arcCount; i++) if (arcs[i].node == n) { a0 = arcs[i].from * 2 * PI; a1 = (arcs[i].from + arcs[i].part) * 2 * PI; r0 = d.hole + d.thick * (float)arcs[i].ring; r1 = r0 + d.thick; return true; }
    return false;
}
