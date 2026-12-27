// Cat Lab OS: how this Pi looks while there is no remote picture. A start with the cat, then a desktop: a bar on top, a window that says in
// words what is going on, and a dock with the four steps to a picture. And the small panel that shows how busy the Pi is.
#include "core.h"
#include <string.h>

enum { INK = 0x1d1d1f, SOFT = 0x55555c, DIM = 0x6e6e76, ORANGE = 0xf08a24, GREEN = 0x28c840, RED = 0xff5f57, YELLOW = 0xfebc2e };

struct size { int up, down; };                                 // the drawing is made for 1280 x 720; everything grows with the monitor

static struct size size_of(const struct canvas *c)
{
    return c->w * 9 < c->h * 16 ? (struct size){ c->w, 1280 } : (struct size){ c->h, 720 };
}

#define S(n) ((n) * s.up / s.down)

static void ground(struct canvas *c, const struct canvas *wall)
{
    if (wall && wall->px && wall->w == c->w && wall->h == c->h) memcpy(c->px, wall->px, (size_t)c->w * c->h * sizeof *c->px);
    else paint_box(c, (struct rect){ 0, 0, c->w, c->h }, 0, 0xe9e4de, 0xc9d3dc, 256);
}

static void middle(struct canvas *c, int x, int w, int y, int size, bool bold, uint32_t color, const char *t)
{
    const int n = paint_width(t, strlen(t), size, bold);
    paint_text(c, n < w ? x + (w - n) / 2 : x, y, size, bold, color, t);
}

// ---- the first seconds

void desk_start(struct canvas *c, unsigned ms)
{
    const struct size s = size_of(c);
    const int cat = S(150), w = S(210), h = S(6) < 2 ? 2 : S(6), done = ms >= 5000 ? w : (int)(w * ms / 5000);
    paint_box(c, (struct rect){ 0, 0, c->w, c->h }, 0, 0x0b0b0d, 0x0b0b0d, 256);
    paint_icon(c, ICON_CAT, (c->w - cat) / 2, c->h / 2 - S(130), cat, 0xf5f5f7, 256);
    const struct rect bar = { (c->w - w) / 2, c->h / 2 + S(84), w, h };
    paint_box(c, bar, h / 2, 0x3a3a3e, 0x3a3a3e, 256);
    if (done > h) paint_box(c, (struct rect){ bar.x, bar.y, done, h }, h / 2, 0xf5f5f7, 0xf5f5f7, 256);
}

// ---- the desktop

static int fits(const char *t, int size, int room)             // how many bytes of it go into one line
{
    const int n = strlen(t);
    int last = 0, blank = 0;
    for (int i = 1; i <= n; i++) {
        if ((t[i] & 0xc0) == 0x80) continue;                   // never inside of a letter (UTF-8)
        if (t[i] == ' ' || !t[i]) {
            if (paint_width(t, i, size, false) <= room) blank = i;
            else break;
        }
    }
    if (blank) return blank;
    for (int i = 1; i <= n; i++) {                             // one long word: cut it
        if ((t[i] & 0xc0) == 0x80) continue;
        if (last && paint_width(t, i, size, false) > room) break;
        last = i;
    }
    return last;
}

static int words(struct canvas *c, int x, int y, int room, int size, int high, int end, uint32_t color, const char *t)     // the next line's y
{
    char line[300];
    while (*t && y <= end) {
        const int n = fits(t, size, room);
        text(line, sizeof line, "%.*s", n, t);
        if (c) paint_text(c, x, y, size, false, color, line);
        for (t += n; *t == ' '; t++) { }
        y += high;
    }
    return y;
}

#ifdef WIFI
// Where the other program has a plug: four bars, how loud a network is
static void sign(struct canvas *c, enum icon icon, int x, int y, int size, uint32_t color, int alpha)
{
    if (icon != ICON_PLUG) return paint_icon(c, icon, x, y, size, color, alpha);
    const int w = size * 3 / 16 < 1 ? 1 : size * 3 / 16, step = (size - w) / 3;
    for (int i = 0; i < 4; i++) {
        const int h = size * (i + 1) * 7 / 32 < 1 ? 1 : size * (i + 1) * 7 / 32;
        paint_box(c, (struct rect){ x + i * step, y + size - h - size / 16, w, h }, w / 2, color, color, alpha);
    }
}
#define NETWORK "Wi-Fi"
#else
#define sign paint_icon
#define NETWORK "Cable"
#endif

static void bar(struct canvas *c, const struct desk *d)
{
    const struct size s = size_of(c);
    const int h = S(30), y = S(20), size = S(14);
    paint_glass(c, (struct rect){ 0, 0, c->w, h }, 0, S(14), 0xffffff, 150);
    paint_icon(c, ICON_CAT, S(16), S(5), S(20), INK, 256);
    const int x = paint_text(c, S(46), y, size, true, INK, "Cat Lab OS");
    char t[48];
    text(t, sizeof t, "%u:%02u", d->seconds / 60, d->seconds % 60);
    int right = c->w - S(16) - paint_width(t, strlen(t), size, false);
    paint_text(c, right, y, size, false, INK, t);
    const char *address = *d->address ? d->address : "no address";
    right -= S(22) + paint_width(address, strlen(address), size, false);
    if (right - S(24) < x + S(10)) return;
    paint_text(c, right, y, size, false, INK, address);
    sign(c, ICON_PLUG, right - S(22), S(7), S(16), INK, 256);
}

static struct rect window_place(const struct canvas *c, const struct desk *d)          // h 0: there is no room for it
{
    const struct size s = size_of(c);
    const int top = S(118), size = S(17), high = S(25);
    int y = S(100);
    for (int i = 0; i < d->words.count; i++)
        y = *d->words.lines[i] ? words(NULL, 0, y, S(484), size, high, c->h, 0, d->words.lines[i]) : y + high / 2;
    y = y + S(62) < S(286) ? S(286) : y + S(62);
    if (top + y > c->h - S(122)) y = c->h - S(122) - top;
    return (struct rect){ S(76), top, S(540), y < S(120) ? 0 : y };
}

static struct rect way(const struct canvas *c, const struct desk *d)                   // where something moves in it
{
    const struct size s = size_of(c);
    const struct rect r = window_place(c, d);
    return (struct rect){ r.x + S(28), r.y + r.h - S(52), r.h ? r.w - 2 * S(28) : 0, S(6) < 2 ? 2 : S(6) };
}

static void window(struct canvas *c, const struct desk *d)
{
    const struct size s = size_of(c);
    const struct rect r = window_place(c, d);
    const int margin = S(28), room = r.w - 2 * margin, high = S(25), size = S(17);
    if (!r.h) return;
    paint_shadow(c, (struct rect){ r.x, r.y + S(12), r.w, r.h }, S(12), S(38), 96);
    paint_glass(c, r, S(12), S(18), 0xffffff, 226);
    paint_box(c, (struct rect){ r.x, r.y + S(38), r.w, S(1) < 1 ? 1 : S(1) }, 0, 0xd8d8dc, 0xd8d8dc, 200);
    static const uint32_t lights[] = { RED, YELLOW, GREEN };
    for (int i = 0; i < 3; i++) paint_box(c, (struct rect){ r.x + S(16) + i * S(21), r.y + S(13), S(13), S(13) }, S(7), lights[i], lights[i], 256);
    middle(c, r.x, r.w, r.y + S(24), S(14), true, SOFT, "Remote screen");

    const int x = r.x + margin;
    int title = S(27);                                         // a long one gets smaller
    while (title > size && paint_width(d->words.title, strlen(d->words.title), title, true) > room) title--;
    paint_text(c, x, r.y + S(38) + S(46), title, true, INK, d->words.title);
    int y = r.y + S(38) + S(80);
    for (int i = 0; i < d->words.count; i++)
        y = *d->words.lines[i] ? words(c, x, y, room, size, high, r.y + r.h - S(66), SOFT, d->words.lines[i]) : y + high / 2;

    const struct rect line = way(c, d);
    if (d->words.trouble != STUCK) paint_box(c, line, line.h / 2, 0xd9d9de, 0xd9d9de, 256);
    const int foot = r.y + r.h - S(20);
    char t[64];
    text(t, sizeof t, "This Pi: %s", *d->address ? d->address : "no address");
    paint_text(c, x, foot, S(13), false, DIM, t);
    text(t, sizeof t, "Waiting for %u:%02u", d->seconds / 60, d->seconds % 60);
    paint_text(c, x + room - paint_width(t, strlen(t), S(13), false), foot, S(13), false, DIM, t);
}

static const struct { enum icon icon; const char *name; uint32_t top, bottom; } tiles[] = {
    { ICON_PLUG, NETWORK, 0xffb057, 0xf0761f }, { ICON_PIN, "Address", 0x6cc3ff, 0x2378e6 },
    { ICON_FIND, "Server", 0xc79bff, 0x7d49dd }, { ICON_SCREEN, "Picture", 0x62dd8c, 0x1da75a },
};
enum { TILES = 4 };

static struct rect dock_place(const struct canvas *c)
{
    const struct size s = size_of(c);
    const int w = TILES * S(58) + (TILES + 1) * S(18), h = S(94);
    return (struct rect){ (c->w - w) / 2, c->h - h - S(12), w, h };
}

static void tile(struct canvas *c, const struct desk *d, int i, int hop)
{
    const struct size s = size_of(c);
    const struct rect r = dock_place(c), b = { r.x + S(18) + i * (S(58) + S(18)), r.y + S(10) - hop, S(58), S(58) };
    const bool done = i < d->words.step, now = i == d->words.step, lit = done || now, bad = now && d->words.trouble;
    paint_shadow(c, (struct rect){ b.x, b.y + S(3), b.w, b.h }, S(14), S(8), lit ? 70 : 30);
    paint_box(c, b, S(14), lit ? tiles[i].top : 0xe4e4e8, lit ? tiles[i].bottom : 0xc6c6cd, 256);
    sign(c, tiles[i].icon, b.x + S(12), b.y + S(12), S(34), 0xffffff, lit ? 256 : 210);
    middle(c, b.x - S(9), b.w + 2 * S(9), r.y + S(85), S(12), true, lit ? INK : SOFT, tiles[i].name);
    if (!done && !bad) return;
    const struct rect badge = { b.x + b.w - S(14), b.y - S(5), S(20), S(20) };
    paint_box(c, badge, S(10), done ? 0x1f9d3d : 0xe0382f, done ? 0x1f9d3d : 0xe0382f, 256);
    paint_icon(c, done ? ICON_CHECK : ICON_CROSS, badge.x + S(4), badge.y + S(4), S(12), 0xffffff, 256);
}

static void dock(struct canvas *c, const struct desk *d)
{
    const struct size s = size_of(c);
    const struct rect r = dock_place(c);
    paint_shadow(c, (struct rect){ r.x, r.y + S(6), r.w, r.h }, S(20), S(22), 70);
    paint_glass(c, r, S(20), S(18), 0xffffff, 130);
    for (int i = 0; i < TILES; i++)
        if (i != d->words.step || d->words.trouble == STUCK) tile(c, d, i, 0);         // that one moves
}

void desk_draw(struct canvas *c, const struct desk *d)
{
    ground(c, d->wall);
    window(c, d);
    dock(c, d);
    bar(c, d);
}

static struct rect again(struct canvas *c, const struct canvas *from, struct rect r)   // what was there before
{
    const int x = r.x < 0 ? 0 : r.x, y = r.y < 0 ? 0 : r.y, right = r.x + r.w > c->w ? c->w : r.x + r.w, end = r.y + r.h > c->h ? c->h : r.y + r.h;
    if (right <= x || end <= y) return (struct rect){ 0, 0, 0, 0 };
    for (int i = y; i < end; i++) memcpy(c->px + (size_t)i * c->w + x, from->px + (size_t)i * c->w + x, (right - x) * sizeof *c->px);
    return (struct rect){ x, y, right - x, end - y };
}

void desk_move(struct canvas *c, const struct canvas *still, const struct desk *d, unsigned ms, struct rect *a, struct rect *b)
{
    const struct size s = size_of(c);
    *a = *b = (struct rect){ 0, 0, 0, 0 };
    if (d->words.trouble == STUCK) return;
    const struct rect line = way(c, d), r = dock_place(c);
    *a = again(c, still, line);
    if (line.w) {                                              // something goes on, nobody knows for how long
        const int part = line.w / 4, at = (int)((uint64_t)(ms % 2400) * (line.w + part) / 2400) - part;
        const int from = at < 0 ? 0 : at, to = at + part > line.w ? line.w : at + part;
        if (to - from >= line.h) paint_box(c, (struct rect){ line.x + from, line.y, to - from, line.h }, line.h / 2, ORANGE, ORANGE, 256);
    }
    const int t = ms % 1200, hop = t < 700 ? S(22) * (t * (700 - t)) / (350 * 350) : 0;    // the icon jumps, as in a dock
    *b = again(c, still, (struct rect){ r.x + S(9) + d->words.step * (S(58) + S(18)) - 2, r.y - S(28) - 2, S(58) + S(18) + 4, S(28) + r.h + 2 });
    tile(c, d, d->words.step, hop);
}

// ---- the panel over the remote picture

struct rect desk_panel_place(const struct canvas *c)
{
    const struct size s = size_of(c);
    const int w = S(268), h = S(132);
    return (struct rect){ c->w - w - S(16) < 0 ? 0 : c->w - w - S(16), S(40), w < c->w ? w : c->w, h < c->h ? h : c->h };
}

void desk_panel(struct canvas *c, const struct load *l)
{
    const struct size s = size_of(c);
    const struct rect r = desk_panel_place(c);
    const int all = l->memory ? l->memory : 1;
    char right[3][24];
    const int part[3] = { l->cpu, (int)((int64_t)l->used * 100 / all), l->rate / 1000 > 100 ? 100 : l->rate / 1000 };      // the cable: 100 MB/s
    static const char *const names[] = { "CPU", "RAM", "NET" };
    static const uint32_t colors[] = { 0xffa23e, 0x5cb8ff, 0x5fdc8a };
    text(right[0], sizeof *right, "%u%%  %u \xc2\xb0""C", l->cpu, l->celsius);
    text(right[1], sizeof *right, "%u / %u MB", l->used, l->memory);
    text(right[2], sizeof *right, "%u.%02u MB/s", l->rate / 1000, l->rate / 10 % 100);
    paint_glass(c, r, S(16), S(16), 0x1c1c20, 200);
    paint_icon(c, ICON_CAT, r.x + S(14), r.y + S(9), S(18), 0xf5f5f7, 256);
    paint_text(c, r.x + S(38), r.y + S(23), S(13), true, 0xf5f5f7, "Cat Lab OS");
    for (int i = 0; i < 3; i++) {
        const int y = r.y + S(48) + i * S(31), x = r.x + S(14), w = r.w - 2 * S(14), h = S(5) < 2 ? 2 : S(5);
        paint_text(c, x, y, S(13), true, 0xf5f5f7, names[i]);
        paint_text(c, x + w - paint_width(right[i], strlen(right[i]), S(13), false), y, S(13), false, 0xdcdce2, right[i]);
        paint_box(c, (struct rect){ x, y + S(7), w, h }, h / 2, 0x55555c, 0x55555c, 256);
        const int n = w * (part[i] > 100 ? 100 : part[i]) / 100;
        if (n > 0) paint_box(c, (struct rect){ x, y + S(7), n < h ? h : n, h }, h / 2, colors[i], colors[i], 256);
    }
}
