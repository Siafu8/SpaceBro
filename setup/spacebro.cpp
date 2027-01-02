// Что ставит этот установщик и как он выглядит. Слева диск, который заполняется вместе с установкой, а сама программа на нём маленькая жёлтая плитка.
#include "setup.h"

static float fly(float t) { const float k = 1 - clamp(t, 0.f, 1.f); return 1 - k * k * k; }
static void art(Rect r, float done, float now, int page) {
    struct Box { float x, y, w, h; int color; Say name; const char* size; };
    static const Say GB = {"ГБ", "ГБ", "GB"};
    static const Box DISK[] = {
        {0, 0, .62f, .34f, 0x5b6ee0, {"Игры", "Ігри", "Games"}, "212"}, {.62f, 0, .38f, .22f, 0xe5584f, {"Видео", "Відео", "Videos"}, "96"}, {.62f, .22f, .38f, .12f, 0x3aa88f, {"Музыка", "Музика", "Music"}, "31"},
        {0, .34f, .4f, .3f, 0xd88a3d, {"Фото", "Фото", "Photos"}, "74"}, {.4f, .34f, .6f, .17f, 0x8a63d2, {"Загрузки", "Завантаження", "Downloads"}, "58"}, {.4f, .51f, .33f, .13f, 0x3f93d1, {"Проекты", "Проєкти", "Projects"}, "27"}, {.73f, .51f, .27f, .13f, 0x6b7583, {"Корзина", "Кошик", "Bin"}, "19"},
        {0, .64f, .3f, .2f, 0x4f9c57, {"Windows", "Windows", "Windows"}, "24"}, {.3f, .64f, .42f, .2f, 0xc2557f, {"Клипы", "Кліпи", "Clips"}, "36"}, {.72f, .64f, .28f, .2f, 0x59677a, {"Старое", "Старе", "Old stuff"}, "15"},
    };
    const int n = (int)(sizeof DISK / sizeof *DISK); const float pad = 22, wide = r.w - pad * 2, tall = r.h - pad * 2, all = calm ? 9 : now * 1.5f; const Rect map = {r.x + pad, r.y + pad, wide, tall};
    for (int i = 0; i < n; i++) {
        const Box& b = DISK[i]; const float t = fly(all - (float)i * .09f); if (t < 1) repaint = true; if (t <= .01f) continue;
        const Rect c = {map.x + b.x * map.w + 1.5f, map.y + b.y * map.h + 1.5f + (1 - t) * 16, b.w * map.w - 3, b.h * map.h - 3}; const u32 color = rgb(b.color);
        gfx::rect(c, 6, blend(PRODUCT.look.side, color, t * .86f)); const u32 ink = (u32)0xffffff00 | (u32)(t * 255);
        gfx::text(b.name.now(), c.x + 11, c.y + 19, 13, 600, ink, LEFT, c.w - 20); Str<20> s(b.size); s.add(' ').add(GB.now()); gfx::text(s.s, c.x + 11, c.y + 36, 12, 500, (ink & ~255u) | (u32)(t * 190), LEFT, c.w - 20);
    }
    // Свободное место и сама программа: загорается по мере установки.
    const float t = fly(all - .9f); if (t < 1) repaint = true; if (t <= .01f) return;
    const Rect free_ = {map.x + 1.5f, map.y + .84f * map.h + 1.5f, map.w - 3, .16f * map.h - 3}; gfx::stroke(free_, 6, 1.2f, blend(PRODUCT.look.side, PRODUCT.look.edge, t)); static const Say FREE = {"Свободно", "Вільно", "Free"}; gfx::text(FREE.now(), free_.x + 11, free_.y + 19, 13, 600, blend(PRODUCT.look.side, PRODUCT.look.muted, t), LEFT, free_.w - 140);
    const float big = free_.h - 16; const Rect me = {free_.x + free_.w - big - 8, free_.y + 8, big, big}; static const u32* face = work::icon(96, PRODUCT.look.card2); gfx::rect(me, 10, blend(PRODUCT.look.side, PRODUCT.look.card2, t));
    if (face) gfx::image(face, 96, 96, me.inset(7), true, 1, t * (.22f + .78f * done));
    gfx::stroke(me, 10, 2, blend(PRODUCT.look.side, PRODUCT.look.edge, t)); if (done > .003f) { gfx::clip({me.x - 2, me.y + me.h * (1 - done) - 1, me.w + 4, me.h * done + 3}); gfx::stroke(me, 10, 2, PRODUCT.look.accent); gfx::unclip(); }  // рамка наливается снизу вместе с установкой
    if (done > .99f) { Str<40> s(PRODUCT.id); s.add(", ").add(work::human(work::weight()).s); gfx::text(s.s, free_.x + 11, free_.y + 37, 12.5f, 600, PRODUCT.look.accent, LEFT, free_.w - big - 30); } else if (page == 1) repaint = true;
}

const Product PRODUCT = {
    "SpaceBro", PRODUCT_VERSION, "SpaceBro.exe", nullptr, "https://github.com/Siafu8/SpaceBro", nullptr,
    {"Карта диска: видно, что занимает место, и можно сразу убрать лишнее.", "Карта диска: видно, що займає місце, і можна одразу прибрати зайве.", "A map of your drive: see what takes the space and clean it up right there."},
    {"Открыть в SpaceBro", "Відкрити в SpaceBro", "Open in SpaceBro"},
    {"Программа уйдёт с компьютера. Твои файлы останутся на месте.", "Програма зникне з комп'ютера. Твої файли лишаться на місці.", "The app will leave this computer. Your files stay where they are."}, {"Удалить и настройки", "Видалити й налаштування", "Remove settings too"}, {"", "", ""},
    false, "", false, "SpaceBro", nullptr,
    {rgb(0x14171b), rgb(0x0e1114), rgb(0x20242a), rgb(0x2a2f37), rgb(0x3a414c), rgb(0xdfe3e9), rgb(0x98a1ae), rgb(0x79828f), rgb(0xf6c445), rgb(0x191304), rgb(0x5fd39a), rgb(0xe5584f)},
    art, nullptr, nullptr,
};
