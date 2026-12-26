// The waiting screen in every situation, on narrow and wide monitors. draw_columns() and draw_message() are the test's own: they
// keep what they get. Most titles and sentences are those of the Linux version (src/view.c there), word for word.
#include "../src/core/core.h"
#include <stdio.h>
#include <string.h>

#define PI "This Pi: "
#define NONE PI "no address"
#define UP .port = true, .cable = true
#define ONLINE UP, .address = "192.0.2.10"

static struct { char title[200], lines[40][200]; int count; } shown;
static char said[3000];                                        // the same words for the log
static int failed;

int draw_columns(const struct canvas *c) { return c->w / 16; }

void draw_message(struct canvas *c, const char *title, const char *const *lines, int count)
{
    (void)c;
    shown.count = count;
    snprintf(shown.title, sizeof shown.title, "%s", title);
    for (int i = 0; i < count && i < 40; i++) snprintf(shown.lines[i], sizeof *shown.lines, "%s", lines[i]);
}

static void draw(int w, const struct settings *s, const struct situation *now)
{
    struct canvas c = { .w = w, .h = w * 9 / 16 };
    memset(&shown, 0, sizeof shown);
    waiting_draw(&c, s, now, said, sizeof said);
}

// Everything above the last three lines, one line behind the other. A blank one becomes "|"
static char *words(void)
{
    static char to[3000];
    *to = 0;
    for (int i = 0; i < shown.count - 3; i++) {
        if (i) strcat(to, " ");
        strcat(to, *shown.lines[i] ? shown.lines[i] : "|");
    }
    return to;
}

static bool same_but_for_spaces(const char *a, const char *b)  // a word that was too long for one line has a space in it now
{
    for (;; a++, b++) {
        while (*a == ' ') a++;
        while (*b == ' ') b++;
        if (*a != *b) return false;
        if (!*a) return true;
    }
}

static const char *bad_shape(int w)                            // NULL: all is well
{
    int columns = w < 640 ? w / 16 : w < 80 * 16 ? w / 16 - 4 : 76;                    // room at the sides, if there is any
    if (!*shown.title) return "no title";
    if ((int)strlen(shown.title) > columns) return "a title that is too long";
    if (shown.count < 4 || shown.count > 40) return "a strange number of lines";
    if (*shown.lines[shown.count - 3]) return "no blank line before the last two";
    if (strncmp(shown.lines[shown.count - 2], PI, strlen(PI))) return "no \"This Pi\" in the last line but one";
    if (strncmp(shown.lines[shown.count - 1], "Waiting for ", 12)) return "no \"Waiting for\" in the last line";
    for (int i = 0; i < shown.count - 3; i++) {
        if ((int)strlen(shown.lines[i]) > columns) return "a line that is too long";
        if (*shown.lines[i] == ' ') return "a line that starts with a space";
    }
    return NULL;
}

static const int widths[] = { 320, 480, 640, 800, 1024, 1280, 1920, 3840 };
#define WIDTHS (int)(sizeof widths / sizeof *widths)

// ---- the words for each situation

static const struct one {
    const char *what;
    struct settings s;
    struct situation now;
    const char *title, *words, *pi, *time;
} all[] = {
    { "a mistake in the file", { .error = "vnc.txt, line 43: there is no setting \"prot\"" }, { UP, .seconds = 2 },
      "The settings file has a mistake", "vnc.txt, line 43: there is no setting \"prot\" | "
      "Put the SD card into a computer, correct vnc.txt, and start again", NONE, "Waiting for 0:02" },
    { "no file", { .error = "There is no vnc.txt on the SD card" }, { ONLINE, .seconds = 60 },
      "The settings file is missing", "There is no vnc.txt on the SD card | "
      "Put the SD card into a computer, copy vnc.txt to it, and start again", PI "192.0.2.10", "Waiting for 1:00" },
    { "a mistake that the rest of the program found", { .error = "There is no keyboard \"xx\"" }, { ONLINE },
      "The settings file has a mistake", "There is no keyboard \"xx\" | "
      "Put the SD card into a computer, correct vnc.txt, and start again", PI "192.0.2.10", "Waiting for 0:00" },
    { "a mistake counts more than all the rest", { .error = "vnc.txt: x", .wifi = true, .start = true }, { .port = false },
      "The settings file has a mistake", "vnc.txt: x | Put the SD card into a computer, correct vnc.txt, and start again",
      NONE, "Waiting for 0:00" },
    { "no network port", { .port = 5900 }, { .seconds = 9 },
      "No wired network", "This Pi has no Ethernet port that works", NONE, "Waiting for 0:09" },
    { "no network port, but Wi-Fi in vnc.txt", { .wifi = true }, { .seconds = 10 },
      "No wired network", "This Pi has no Ethernet port that works, and this version has no Wi-Fi", NONE, "Waiting for 0:10" },
    { "no cable", { .port = 5900 }, { .port = true, .seconds = 59 },
      "No network cable", "Plug a cable into the Ethernet port", NONE, "Waiting for 0:59" },
    { "no cable, but Wi-Fi in vnc.txt", { .wifi = true }, { .port = true, .seconds = 61 },
      "No network cable", "This version has no Wi-Fi: plug in a network cable", NONE, "Waiting for 1:01" },
    { "the cable was pulled out", { .port = 5900 },
      { .port = true, .address = "192.0.2.10", .server = "mac.local:5900", .reason = "old", .seconds = 3599 },
      "No network cable", "Plug a cable into the Ethernet port", PI "192.0.2.10", "Waiting for 59:59" },
    { "no address yet", { .wifi = true }, { UP, .seconds = 3600 },
      "Waiting for a network address", "The network has not given this Pi an address yet",
      NONE, "Waiting for 60:00" },
    { "looking for a server", { .server = "find" }, { UP, .address = "198.51.100.200", .seconds = 7 },
      "Looking for a screen to show", "Asking the network for VNC servers", PI "198.51.100.200", "Waiting for 0:07" },
    { "none of that name", { .server = "find b" },
      { ONLINE, .reason = "There is \"Anna\xe2\x80\x99s Mac\", but not \"b\"", .seconds = 7 },
      "Looking for a screen to show", "There is \"Anna\xe2\x80\x99s Mac\", but not \"b\"", PI "192.0.2.10", "Waiting for 0:07" },
    { "trying one", { .port = 5900 }, { ONLINE, .server = "192.0.2.20:5900", .seconds = 1 },
      "Waiting for the remote screen", "192.0.2.20:5900 Connecting", PI "192.0.2.10", "Waiting for 0:01" },
    { "it does not answer", { .port = 5900 },
      { ONLINE, .server = "Anna\xe2\x80\x99s Mac (192.0.2.20:5900)", .seconds = 4294967295,
        .reason = "The computer is there, but no VNC server runs on it" },
      "Waiting for the remote screen",
      "Anna\xe2\x80\x99s Mac (192.0.2.20:5900) The computer is there, but no VNC server runs on it",
      PI "192.0.2.10", "Waiting for 71582788:15" },
    { "logged in", { .port = 5900 }, { ONLINE, .server = "mac.local:5901", .reason = "old", .connected = true, .seconds = 3 },
      "Connected", "mac.local:5901 Its first picture is on the way", PI "192.0.2.10", "Waiting for 0:03" },
    { "start in vnc.txt", { .start = true }, { ONLINE, .server = "mac.local:5900" },
      "Waiting for the remote screen", "mac.local:5900 Connecting \"start\" in vnc.txt does nothing in this version",
      PI "192.0.2.10", "Waiting for 0:00" },
    { "dns in vnc.txt, but no fixed address", { .idle_dns = true }, { ONLINE, .server = "mac.local:5900" },
      "Waiting for the remote screen", "mac.local:5900 Connecting \"dns\" in vnc.txt needs a fixed address",
      PI "192.0.2.10", "Waiting for 0:00" },
};

static void each_situation(void)
{
    for (const struct one *o = all; o < all + sizeof all / sizeof *all; o++) {
        static char got[4000], wanted[400];
        bool good = true;
        for (int i = 0; i < WIDTHS && good; i++) {
            draw(widths[i], &o->s, &o->now);
            const char *shape = bad_shape(widths[i]);
            snprintf(wanted, sizeof wanted, "%s %s", o->title, o->words);
            snprintf(got, sizeof got, "%s %s", shown.title, words());
            good = !shape && same_but_for_spaces(got, wanted) && (widths[i] < 640 || !strcmp(shown.title, o->title)) &&
                   !strcmp(shown.lines[shown.count - 2], o->pi) && !strcmp(shown.lines[shown.count - 1], o->time);
            if (!good)
                printf("FAILED %s, %d pixels wide: got \"%s: %s %s, %s\", wanted \"%s: %s %s, %s\"%s%s\n", o->what, widths[i],
                       shown.title, words(), shown.lines[shown.count - 2], shown.lines[shown.count - 1],
                       o->title, o->words, o->pi, o->time, shape ? "; " : "", shape ? shape : "");
        }
        if (good) printf("ok %s: \"%s\"\n", o->what, o->title);
        failed |= !good;
    }
}

// ---- what holds for all of them

static void every_situation(void)
{
    static const char *const errors[] = { "", "vnc.txt, line 2: stats is yes or no", "There is no vnc.txt on the SD card" };
    int count = 0, bad = 0;
    for (int bits = 0; bits < 256 * 3 * WIDTHS * 2; bits++) {
        int w = widths[bits / (256 * 3) % WIDTHS];
        struct settings s = { .wifi = bits & 1, .start = bits & 2, .idle_dns = bits / (256 * 3) >= WIDTHS };
        struct situation now = { .port = bits & 4, .cable = bits & 8, .connected = bits & 16, .seconds = bits };
        strcpy(s.error, errors[bits / 256 % 3]);
        if (bits & 32) strcpy(now.address, "198.51.100.254");
        if (bits & 64) strcpy(now.server, "a computer with quite a long name (198.51.100.253:5900)");
        if (bits & 128) strcpy(now.reason, "It wants a password that is not the one in vnc.txt, and says no more about it");
        draw(w, &s, &now);
        const char *shape = bad_shape(w), *got = words();
        bool wants_wifi = s.wifi && !*s.error && (!now.port || !now.cable), wants_start = s.start && !*s.error;
        bool wants_dns = s.idle_dns && !*s.error;
        char time[40];
        snprintf(time, sizeof time, "Waiting for %d:%02d", bits / 60, bits % 60);
        if (!shape && strcmp(shown.lines[shown.count - 1], time)) shape = "another time";
        if (!shape && strcmp(shown.lines[shown.count - 2], bits & 32 ? PI "198.51.100.254" : NONE)) shape = "another address";
        if (!shape && wants_wifi != !!strstr(got, "version has no Wi-Fi")) shape = "Wi-Fi";
        if (!shape && wants_start != !!strstr(got, "\"start\"")) shape = "start";
        if (!shape && wants_dns != !!strstr(got, "\"dns\"")) shape = "dns";
        char log[3000] = "";                                   // the title and all lines but the empty ones
        snprintf(log, sizeof log, "%s:", shown.title);
        for (int i = 0; i < shown.count - 3; i++)
            if (*shown.lines[i]) snprintf(log + strlen(log), sizeof log - strlen(log), " %s", shown.lines[i]);
        if (!shape && strcmp(said, log)) shape = "other words for the log";
        if (shape && bad++ < 5) printf("FAILED situation %d, %d pixels wide: got %s in \"%s\"\n", bits, w, shape, got);
        count++;
    }
    if (!bad) printf("ok %d situations: no line too long, the last two always there, a word about Wi-Fi, start and dns\n", count);
    failed |= bad > 0;
}

static void check(const char *what, const char *got, const char *wanted)
{
    bool same = !strcmp(got, wanted);
    if (same) printf("ok %s\n", what);
    else printf("FAILED %s: got \"%s\", wanted \"%s\"\n", what, got, wanted);
    failed |= !same;
}

static const char *twenty_columns(const char *name)            // the lines it takes
{
    static const char after[] = " Its first picture is on the way";
    static const struct settings s = { .port = 5900 };
    struct situation now = { ONLINE, .connected = true };
    strcpy(now.server, name);
    draw(20 * 16, &s, &now);
    char *got = words(), *end = strstr(got, after);
    if (end) *end = 0;
    return got;
}

static void long_words(void)
{
    check("a word that is longer than the line", twenty_columns("abcdefghijklmnopqrstuvwxyz0123456789.local:5900 is it"),
          "abcdefghijklmnopqrst uvwxyz0123456789.loc al:5900 is it");
    check("... is not cut inside of a letter", twenty_columns("abcdefghijklmnopqrs\xe2\x80\x99s-mac.local"),
          "abcdefghijklmnopqrs \xe2\x80\x99s-mac.local");
    check("... that is not UTF-8 at all, does not stop it",
          twenty_columns("\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80"),
          "\x80 \x80 \x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80\x80");
    twenty_columns("twenty characters of twenty");
    check("a line that is exactly full, and one behind it", shown.lines[0], "twenty characters of");
    twenty_columns("twenty characters of");
    check("... and nothing behind it", shown.lines[0], "twenty characters of");

    static const struct settings s = { .port = 5900 };
    struct situation now = { ONLINE };
    memset(now.server, 'a', sizeof now.server - 1);
    memset(now.reason, 'b', sizeof now.reason - 1);
    char full[100] = "";
    for (int i = 0; i < WIDTHS; i++) {
        draw(widths[i], &s, &now);
        const char *line = shown.lines[*shown.lines[0] == 'a' ? 0 : 1];                // the first may be the rest of the title
        snprintf(full + strlen(full), sizeof full - strlen(full), "%d:%d ", widths[i], (int)strlen(line));
    }
    check("pixels of the monitor, and letters in a full line", full,
          "320:20 480:30 640:36 800:46 1024:60 1280:76 1920:76 3840:76 ");
    const char *shape = NULL;
    for (int w = 0; w < 700 && !shape; w++) {                  // also one that has no room for a single letter
        draw(w, &s, &now);
        shape = bad_shape(w < 16 ? 16 : w);
    }
    check("the longest names and reasons there are, on any width", shape ? shape : "fine", "fine");
    char little[30];
    struct canvas c = { .w = 1280, .h = 720 };
    waiting_draw(&c, &s, &now, little, sizeof little);
    check("little room for the words of the log", little, "Waiting for the remote screen");
}

int main(void)
{
    each_situation();
    every_situation();
    long_words();
    return failed;
}
