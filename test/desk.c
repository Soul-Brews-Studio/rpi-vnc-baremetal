// The desktop on monitors of any size: nothing is drawn outside of the canvas (the sanitizers watch that), what moves leaves nothing
// behind, and the words are there. How it looks can only be judged by eye: just prove takes pictures.
#include "../src/core/core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed;

static void check(const char *what, bool good, int w, int h)
{
    if (!good) printf("FAILED %s, on %dx%d\n", what, w, h);
    failed |= !good;
}

static struct canvas make(int w, int h) { return (struct canvas){ calloc((size_t)w * h, 4), w, h }; }

static bool inside(const struct canvas *c, struct rect r)
{
    return !r.w || (r.x >= 0 && r.y >= 0 && r.w > 0 && r.h > 0 && r.x + r.w <= c->w && r.y + r.h <= c->h);
}

static long different(const struct canvas *a, const struct canvas *b, struct rect p, struct rect q)     // outside of the two
{
    long n = 0;
    for (int y = 0; y < a->h; y++)
        for (int x = 0; x < a->w; x++) {
            if (x >= p.x && x < p.x + p.w && y >= p.y && y < p.y + p.h) continue;
            if (x >= q.x && x < q.x + q.w && y >= q.y && y < q.y + q.h) continue;
            n += a->px[(size_t)y * a->w + x] != b->px[(size_t)y * a->w + x];
        }
    return n;
}

int main(void)
{
    static const int sizes[][2] = { { 640, 400 }, { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1920, 1080 }, { 1080, 1920 },
                                    { 3840, 2160 }, { 100, 60 }, { 1, 1 }, { 37, 900 }, { 2000, 50 } };
    static char longest[2][200];
    memset(longest[0], 'M', 159);
    for (int i = 0; i < 199; i++) longest[1][i] = i % 9 == 8 ? ' ' : 'W';
    static const struct rect none;
    int seen = 0;
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        const int w = sizes[i][0], h = sizes[i][1];
        struct canvas still = make(w, h), c = make(w, h), before = make(w, h);
        const size_t n = (size_t)w * h * 4;
        for (unsigned ms = 0; ms < 7000; ms += 700) desk_start(&c, ms, !ms);
        for (int step = 0; step < 4; step++) {
            for (int trouble = NO_TROUBLE; trouble <= STUCK; trouble++) {
                struct desk d = { NULL, { "Waiting for the remote screen", { longest[0], "", longest[1], "vnc.txt", "\xff\xc3" }, 5, step, trouble },
                                  step ? "198.51.100.254" : "", 4294967295 };
                desk_draw(&still, &d);
                memcpy(c.px, still.px, n);
                struct rect a, b;
                desk_move(&c, &still, &d, 1550, &a, &b);
                check("what moves is on the canvas", inside(&c, a) && inside(&c, b), w, h);
                check("nothing else changes", !different(&c, &still, a, b), w, h);
                check("something moves unless it is stuck", w < 640 || h < 400 || (trouble == STUCK) == !different(&c, &still, none, none), w, h);
                memcpy(before.px, c.px, n);
                for (unsigned ms = 0; ms < 5000; ms += 370) desk_move(&c, &still, &d, ms, &a, &b);
                desk_move(&c, &still, &d, 1550, &a, &b);
                check("the same moment looks the same", !different(&c, &before, none, none), w, h);
                seen++;
            }
        }
        struct load l = { 100, 4294967295, 4294967295, 0, 4294967295 };
        const struct rect r = desk_panel_place(&c);
        check("the panel is on the canvas", w < 100 || h < 100 || inside(&c, r), w, h);
        memcpy(before.px, c.px, n);
        desk_panel(&c, &l);
        check("the panel stays in its place", !different(&c, &before, r, none), w, h);
        free(still.px), free(c.px), free(before.px);
    }
    if (!failed) printf("ok %d desktops, on monitors from 1x1 to 3840x2160\n", seen);
    return failed;
}
