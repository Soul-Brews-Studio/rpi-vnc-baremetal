// Any bytes as text on monitors of any size: nothing is written outside of the canvas or of the panel, and only in three colors.
#include "../src/core/core.h"
#include <stdlib.h>
#include <string.h>

#define UNDER 0x336699

int LLVMFuzzerTestOneInput(const uint8_t *in, size_t size)
{
    if (size < 6 || size > 2000) return 0;
    struct canvas c = { .w = 1 + in[1] % 128, .h = 1 + in[2] % 128 };
    if (in[0] % 4 == 1) c = (struct canvas){ .w = 1 + in[1] * 9, .h = 1 + in[2] % 32 };
    if (in[0] % 4 == 2) c = (struct canvas){ .w = 1 + in[1] % 70, .h = 1390 + in[2] % 40 };
    const int columns = in[3], most = 1 + in[4] % 20;
    const size_t n = (size_t)c.w * c.h;
    char *all = malloc(size - 4);                              // the texts, one after the other, and a 0 behind the last one
    const char *text[20];
    int count = 0;
    c.px = malloc(n * 4);
    if (!all || !c.px) abort();
    memcpy(all, in + 5, size - 5);
    all[size - 5] = 0;
    for (size_t at = 0; at < size - 4 && count < most; at += strlen(all + at) + 1) text[count++] = all + at;
    if (draw_columns(&c) != c.w / (c.h >= 1400 ? 32 : 16)) abort();

    for (size_t i = 0; i < n; i++) c.px[i] = UNDER;
    struct rect r = draw_panel(&c, columns, text, count);
    if (r.y != 0 || r.w < 1 || r.h < 1 || r.x + r.w != c.w || r.h > c.h || r.x < 0) abort();
    if (r.w != (columns * 16 + 16 < c.w ? columns * 16 + 16 : c.w) || r.h != (count * 32 + 16 < c.h ? count * 32 + 16 : c.h)) abort();
    for (int y = 0; y < c.h; y++)
        for (int x = 0; x < c.w; x++) {
            uint32_t p = c.px[(size_t)y * c.w + x];
            if (x >= r.x && y < r.h ? p != 0x10151c && p != 0xffffff : p != UNDER) abort();
        }
    draw_message(&c, text[0], text + 1, count - 1);
    for (size_t i = 0; i < n; i++)
        if (c.px[i] != 0x10151c && c.px[i] != 0xffffff && c.px[i] != 0x9fb3c8) abort();
    free(all), free(c.px);
    return 0;
}
