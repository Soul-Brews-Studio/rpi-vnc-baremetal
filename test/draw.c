// Draws messages and panels and compares them with the pictures of two other programs: the version of this project for Linux, and
// one in Python that has only the original letters. "draw DIRECTORY" also leaves some of the pictures there, to look at.
#include "../src/core/core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINES(...) (const char *const[]){ __VA_ARGS__ }, sizeof (const char *const[]){ __VA_ARGS__ } / sizeof(char *)
#define UNDER 0x336699                                         // what is on a canvas before something is drawn

static int failed;

static void check(bool ok, const char *what, const char *got, ...)
{
    va_list a;
    printf("%s %s", ok ? "ok" : "FAILED", what);
    if (!ok) {
        printf(": got ");
        va_start(a, got);
        vprintf(got, a);
        va_end(a);
        failed = 1;
    }
    putchar('\n');
}

static struct canvas canvas(int w, int h)                      // exactly as large as it has to be: the sanitizer watches its ends
{
    struct canvas c = { malloc((size_t)w * h * 4), w, h };
    for (size_t i = 0; i < (size_t)w * h; i++) c.px[i] = UNDER;
    return c;
}

static uint32_t crc(const struct canvas *c, struct rect r)     // the CRC-32 of zlib, over red, green, blue of each pixel
{
    uint32_t sum = ~0u;
    for (int y = r.y; y < r.y + r.h; y++)
        for (int x = r.x; x < r.x + r.w; x++)
            for (int shift = 16; shift >= 0; shift -= 8) {
                sum ^= c->px[(size_t)y * c->w + x] >> shift & 255;
                for (int bit = 0; bit < 8; bit++) sum = sum >> 1 ^ (sum & 1 ? 0xedb88320 : 0);
            }
    return ~sum;
}

static void message(int w, int h, uint32_t wanted, const char *name, const char *title, const char *const *lines, int count)
{
    char what[100];
    struct canvas c = canvas(w, h);
    draw_message(&c, title, lines, count);
    uint32_t is = crc(&c, (struct rect){ 0, 0, w, h });
    snprintf(what, sizeof what, "%dx%d: %s", w, h, name);
    check(is == wanted, what, "a picture with the CRC-32 %08x, wanted %08x", is, wanted);
    free(c.px);
}

static void panel(int w, int h, struct rect at, uint32_t wanted, const char *name, int columns, const char *const *lines,
                  int count)
{
    char what[100];
    struct canvas c = canvas(w, h);
    struct rect r = draw_panel(&c, columns, lines, count);
    uint32_t is = crc(&c, (struct rect){ 0, 0, w, h });
    snprintf(what, sizeof what, "%dx%d: %s", w, h, name);
    check(is == wanted && !memcmp(&r, &at, sizeof r), what,
          "%dx%d at %d,%d in a picture with the CRC-32 %08x, wanted %dx%d at %d,%d and %08x",
          r.w, r.h, r.x, r.y, is, at.w, at.h, at.x, at.y, wanted);
    free(c.px);
}

// The CRC-32s are those of proof/virt-no-cable.png, pi3-mistake-in-vnc-txt.png and pi3-panel.png in the version for Linux: what
// an emulated Pi had on its monitor there. Of the third one only the panel, which is all that we draw.
static void as_on_linux(void)
{
    message(1280, 720, 0x82b38196, "a message as on Linux", "No network cable",
            LINES("Plug a cable into the Ethernet port", " ", "This Pi: no address", "Waiting for 0:03"));
    message(1280, 720, 0x12267551, "a longer one as on Linux", "The settings file has a mistake",
            LINES("vnc.txt, line 43: there is no setting \"prot\"", " ",
                  "Put the SD card into a computer, correct vnc.txt, and start again", " ",
                  "This Pi: no address", "Waiting for 0:02"));
    struct canvas c = canvas(1280, 720);
    struct rect r = draw_panel(&c, 22, LINES("CPU   0%  25 C", "GPU  not reported", "RAM  13%  122/916 MB"));
    uint32_t is = crc(&c, r);
    check(r.x == 912 && !r.y && r.w == 368 && r.h == 112 && is == 0xd9d94314, "1280x720: the panel as on Linux",
          "%dx%d at %d,%d with the CRC-32 %08x, wanted 368x112 at 912,0 with d9d94314", r.w, r.h, r.x, r.y, is);
    free(c.px);
}

// From here on the CRC-32s are those of pictures that a Python program drew with Pillow, by the rules of the version for Linux
// and with the letters of ter-u32b.bdf: the file in the source of Debian's package from which its console font is made.
static const char *const waiting[] = { "Müller’s Mac at 192.0.2.7", "It does not answer on port 5900", "",
                                       "This Pi: 198.51.100.4", "Waiting for 1:07" };
static const char *const stats[] = { "CPU  12%  48 C", "GPU  not reported", "RAM  13%  122/916 MB" };

static void save(const char *directory, const char *name, const struct canvas *c)
{
    char path[500];
    snprintf(path, sizeof path, "%s/%s-%dx%d.ppm", directory, name, c->w, c->h);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6 %d %d 255\n", c->w, c->h);
    for (size_t i = 0; i < (size_t)c->w * c->h; i++)
        for (int shift = 16; shift >= 0; shift -= 8) putc(c->px[i] >> shift & 255, f);
    fclose(f);
}

static void monitors(const char *directory)
{
    static const struct { int w, h; uint32_t message; struct rect at; uint32_t panel; } monitor[] = {
        { 320, 200, 0x82255a2b, { 0, 0, 320, 112 }, 0xc270efc8 },
        { 640, 480, 0xdabd0636, { 272, 0, 368, 112 }, 0xf6d52071 },
        { 1280, 720, 0x3767737e, { 912, 0, 368, 112 }, 0x081de026 },
        { 1920, 1080, 0x3747474e, { 1552, 0, 368, 112 }, 0x77e63966 },
        { 3840, 2160, 0xe7224101, { 3472, 0, 368, 112 }, 0x667dd6ea } };
    for (size_t i = 0; i < sizeof monitor / sizeof *monitor; i++) {
        const int w = monitor[i].w, h = monitor[i].h;
        message(w, h, monitor[i].message, "a message", "Waiting for the remote screen", waiting, 5);
        panel(w, h, monitor[i].at, monitor[i].panel, "the panel, and nothing around it", 22, stats, 3);
        if (!directory) continue;
        struct canvas c = canvas(w, h);
        draw_panel(&c, 22, stats, 3);
        save(directory, "panel", &c);
        draw_message(&c, "Waiting for the remote screen", waiting, 5);
        save(directory, "message", &c);
        free(c.px);
    }
}

static void limits(void)
{
    static const char title[] = "Waiting for the remote screen";
    char wide[82];
    memset(wide, 'x', sizeof wide);
    wide[81] = 0;
    message(2560, 1440, 0xd04fdebc, "one line does not fit in large letters, so all are small", title, LINES(wide));
    wide[80] = 0;
    message(2560, 1440, 0x29132a33, "it just fits, so all are large", title, LINES(wide));
    message(2560, 1399, 0x16eb6cd7, "a monitor that is not high enough for large letters", title, LINES(wide));
    message(1281, 721, 0xd5e89bcd, "an odd size", "Two letters more", LINES("odd"));
    message(1280, 720, 0x95b4fe36, "only a title", title, NULL, 0);
    message(17, 33, 0x9def79b7, "a very small monitor", title, waiting, 5);
    message(1, 1, 0xc0d3c039, "the smallest one", title, waiting, 5);
    panel(100, 50, (struct rect){ 0, 0, 100, 50 }, 0x804c1091, "a panel that is larger than the monitor", 22, stats, 3);
    panel(1280, 720, (struct rect){ 1184, 0, 96, 112 }, 0x2d627616, "lines that are longer than the panel", 5, stats, 3);
    panel(1280, 720, (struct rect){ 912, 0, 368, 16 }, 0x31999481, "a panel without lines", 22, NULL, 0);
}

static void columns(int w, int h, int wanted)
{
    char what[100];
    int is = draw_columns(&(struct canvas){ NULL, w, h });
    snprintf(what, sizeof what, "%dx%d: there is room for %d letters in a line", w, h, wanted);
    check(is == wanted, what, "%d", is);
}

// All blocks of letters that look in Debian's font as in the original file; a few others got the shape of a similar letter there
static void alphabets(void)
{
    static const int block[][2] = { { 0x20, 0x7e }, { 0xae, 0x113 }, { 0x116, 0x127 }, { 0x150, 0x165 }, { 0x16a, 0x17e },
                                    { 0x38e, 0x3a1 }, { 0x3a3, 0x3ce }, { 0x400, 0x423 }, { 0x425, 0x45f } };
    static char line[9][300];
    const char *lines[9];
    for (int i = 0; i < 9; i++) {
        char *to = line[i];
        for (int c = block[i][0]; c <= block[i][1]; c++) {
            if (c >= 0x80) *to++ = 0xc0 | c >> 6;
            *to++ = c < 0x80 ? c : 0x80 | (c & 63);
        }
        lines[i] = line[i];
    }
    panel(1648, 304, (struct rect){ 0, 0, 1648, 304 }, 0x2b4a299e, "Latin, Greek and Cyrillic letters", 102, lines, 9);
}

// What stands there for a text: worked out by Python, which makes one character out of each byte that belongs to none with
// bytes.decode("utf-8", "surrogateescape"). Letters are missing in the font if its table does not have them.
static void utf8(const char *what, const char *given, const char *wanted)
{
    struct canvas a = canvas(320, 48), b = canvas(320, 48);
    draw_panel(&a, 19, &given, 1);
    draw_panel(&b, 19, &wanted, 1);
    bool same = !memcmp(a.px, b.px, 320 * 48 * 4);
    draw_message(&a, given, NULL, 0);                          // it must also be in the middle
    draw_message(&b, wanted, NULL, 0);
    check(same && !memcmp(a.px, b.px, 320 * 48 * 4), what, "something else than \"%s\"", wanted);
    free(a.px), free(b.px);
}

int main(int argc, char **argv)
{
    as_on_linux();
    monitors(argc > 1 ? argv[1] : NULL);
    limits();
    columns(320, 200, 20), columns(1366, 768, 85), columns(1920, 1080, 120), columns(3840, 2160, 120), columns(1080, 1920, 33);
    alphabets();
    utf8("letters that the font does not have", "\xe0\xb8\x81\xe0\xb8\xb2 \xe6\x97\xa5 \xf0\x9f\x8d\x93.", "?? ? ?.");
    utf8("control characters", "a\tb\x7f" "c\xc2\x85" "d", "a?b?c?d");
    utf8("bytes that begin nothing", "a\x80\xbf\xfe\xff\xf8\x90\x80\x80" "b", "a????????b");
    utf8("Latin-1", "M\xfcller", "M?ller");
    utf8("a letter that stops too early", "a\xe2\x80" "b\xf0\x9f\x8d" "c\xc3", "a??b???c?");
    utf8("... only that, and the text is over", "\xf0\x9f\x8d", "???");
    utf8("letters in more bytes than needed", "\xc0\xaf\xc1\x81 \xe0\x81\x81 \xf0\x80\x81\x81", "???? ??? ????");
    utf8("halves of UTF-16", "\xed\xa0\xbc\xed\xbd\x93", "??????");
    utf8("numbers that Unicode does not have", "\xf4\x90\x80\x80 \xf5\x80\x80\x80", "???? ????");
    utf8("the first and the last in 2, 3 and 4 bytes",
         "\xc2\x80\xdf\xbf \xe0\xa0\x80\xef\xbf\xbf \xf0\x90\x80\x80\xf4\x8f\xbf\xbf", "?? ?? ??");
    return failed;
}
