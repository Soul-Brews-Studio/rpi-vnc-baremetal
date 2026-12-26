// Text on the monitor: the screen with a message, and the small panel in the corner. Text is UTF-8; there is a "?" for each
// character that the font does not have, and for each byte that belongs to no character.
#include "core.h"


enum { WIDTH = 16, HEIGHT = 32 };                              // of a letter; twice that in a message on a large monitor
enum { BACK = 0x10151c, BRIGHT = 0xffffff, LIGHT = 0x9fb3c8 };

static int large(const struct canvas *c)                       // 1 or 0: sizes are shifted by it
{
    return c->h >= 1400;
}

// Takes the next character from a text that has one
static uint32_t next(const char **text)
{
    static const uint32_t least[] = { 0, 0x80, 0x800, 0x10000 };                // with 1, 2 or 3 more bytes; less is no UTF-8
    const uint8_t *t = (const uint8_t *)(*text)++;
    if (*t < 0x80) return *t;
    const int more = *t < 0xc0 || *t >= 0xf8 ? 0 : *t < 0xe0 ? 1 : *t < 0xf0 ? 2 : 3;
    uint32_t c = *t & 0x3f >> more;
    for (int i = 1; i <= more; i++) {
        if ((t[i] & 0xc0) != 0x80) return '?';                 // also at the end of the text
        c = c << 6 | (t[i] & 0x3f);
    }
    if (!more || c < least[more] || c > 0x10ffff || (c >= 0xd800 && c < 0xe000)) return '?';
    *text += more;
    return c;
}

static size_t length(const char *t)                            // in characters
{
    size_t n = 0;
    for (; *t; n++) next(&t);
    return n;
}

static int find(uint32_t character)                            // its shape, or -1
{
    int low = 0, high = font_characters;
    while (low < high) {
        int middle = (low + high) / 2;
        if (font_character[middle][0] < character) low = middle + 1;
        else high = middle;
    }
    return low < font_characters && font_character[low][0] == character ? font_character[low][1] : -1;
}

// From here on "left" and "top" are never less than 0. What does not fit is cut off on the right and below.
static void letter(struct canvas *c, int left, int top, int big, uint32_t color, uint32_t character)
{
    int shape = find(character);
    if (shape < 0) shape = find('?');
    const int w = c->w - left < WIDTH << big ? c->w - left : WIDTH << big;
    for (int y = 0; y < HEIGHT << big && top + y < c->h; y++) {
        const int row = font_shape[shape][y >> big];
        uint32_t *to = c->px + (size_t)(top + y) * c->w + left;
        for (int x = 0; row && x < w; x++)                     // nearly half of the rows are empty
            if (row << (x >> big) & 0x8000) to[x] = color;
    }
}

static void line(struct canvas *c, int left, int top, int big, uint32_t color, const char *t)
{
    for (; *t && left < c->w; left += WIDTH << big) letter(c, left, top, big, color, next(&t));
}

static void centered(struct canvas *c, int top, int big, uint32_t color, const char *t)
{
    const size_t room = c->w, n = length(t) * (WIDTH << big);
    line(c, n < room ? (room - n) / 2 : 0, top, big, color, t);
}

static void clear(struct canvas *c, struct rect r)
{
    for (int y = r.y; y < r.y + r.h; y++) {
        uint32_t *to = c->px + (size_t)y * c->w + r.x;
        for (int x = 0; x < r.w; x++) to[x] = BACK;
    }
}

void draw_message(struct canvas *c, const char *title, const char *const *lines, int count)
{
    size_t longest = length(title);
    for (int i = 0; i < count; i++) {
        size_t n = length(lines[i]);
        if (n > longest) longest = n;
    }
    const int big = large(c) && longest <= (size_t)c->w / (WIDTH * 2), high = HEIGHT << big;
    int y = (c->h - high * (count * 5 / 4 + 3)) / 2;
    if (y < 0) y = 0;                                          // the last lines are cut off, not the title
    clear(c, (struct rect){ 0, 0, c->w, c->h });
    centered(c, y, big, BRIGHT, title);
    y += high * 5 / 2;
    for (int i = 0; i < count && y < c->h; i++, y += high * 5 / 4) centered(c, y, big, LIGHT, lines[i]);
}

int draw_columns(const struct canvas *c)
{
    return c->w / (WIDTH << large(c));
}

struct rect draw_panel(struct canvas *c, int columns, const char *const *lines, int count)
{
    struct rect r = { .w = (columns + 1) * WIDTH, .h = count * HEIGHT + WIDTH };
    if (r.w > c->w) r.w = c->w;
    if (r.h > c->h) r.h = c->h;
    r.x = c->w - r.w;
    clear(c, r);
    for (int i = 0; i < count; i++) line(c, r.x + WIDTH / 2, i * HEIGHT + WIDTH / 2, 0, BRIGHT, lines[i]);
    return r;
}
