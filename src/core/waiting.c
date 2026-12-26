// The screen while there is no picture: what this Pi is waiting for, in plain words, and what somebody can do about it.
// It is drawn again every second, so it always tells how things are now.
#include "core.h"
#include <string.h>

enum { WIDTH = 76, LINES = 16, LAST = 3 };                     // longer is hard to read. LAST: a blank, the address, the time

struct page { int room, count; char title[WIDTH + 1], lines[LINES - LAST][WIDTH + 1]; };

static int fits(const char *s, int room)                       // how much of it goes into one line
{
    int n = strlen(s);
    if (n <= room) return n;
    for (n = room; n && s[n] != ' '; n--);
    if (n) return n;
    for (n = room; n > 1 && (s[n] & 0xc0) == 0x80; n--);       // one long word: cut it, but not inside of a letter (UTF-8)
    return n;
}

static void add(struct page *p, const char *s)                 // a long one goes on in the next line
{
    do {
        int n = fits(s, p->room);
        if (p->count < LINES - LAST) text(p->lines[p->count++], sizeof *p->lines, "%.*s", n, s);
        s += n;
        while (*s == ' ') s++;
    } while (*s);
}

static void title(struct page *p, const char *s)               // on a narrow monitor it goes on in the first line
{
    int n = fits(s, p->room);
    text(p->title, sizeof p->title, "%.*s", n, s);
    while (s[n] == ' ') n++;
    if (s[n]) add(p, s + n);
}

static void explain(struct page *p, const struct settings *s, const struct situation *now)
{
    if (*s->error) {
        bool missing = !strncmp(s->error, "There is no vnc.txt", 19);          // see settings_read
        title(p, missing ? "The settings file is missing" : "The settings file has a mistake");
        add(p, s->error);
        add(p, "");
        add(p, missing ? "Put the SD card into a computer, copy vnc.txt to it, and start again"
                       : "Put the SD card into a computer, correct vnc.txt, and start again");
        return;
    }
    if (!now->port) {
        title(p, "No wired network");
        add(p, s->wifi ? "This Pi has no Ethernet port that works, and this version has no Wi-Fi"
                       : "This Pi has no Ethernet port that works");
    } else if (!now->cable) {
        title(p, "No network cable");
        add(p, s->wifi ? "This version has no Wi-Fi: plug in a network cable" : "Plug a cable into the Ethernet port");
    } else if (!*now->address) {
        title(p, "Waiting for a network address");
        add(p, "The network has not given this Pi an address yet");
    } else if (!*now->server) {
        title(p, "Looking for a screen to show");
        add(p, *now->reason ? now->reason : "Asking the network for VNC servers");
    } else if (now->connected) {
        title(p, "Connected");
        add(p, now->server);
        add(p, "Its first picture is on the way");
    } else {
        title(p, "Waiting for the remote screen");
        add(p, now->server);
        add(p, *now->reason ? now->reason : "Connecting");
    }
    if (s->idle_dns) add(p, "\"dns\" in vnc.txt needs a fixed address");
    if (s->start) add(p, "\"start\" in vnc.txt does nothing in this version");
}

void waiting_draw(struct canvas *c, const struct settings *s, const struct situation *now, char *said, size_t size)
{
    int room = draw_columns(c);
    if (room >= 40) room -= 4;                                 // two letters at each side stay free, unless it is narrow
    struct page p = { .room = room < 1 ? 1 : room > WIDTH ? WIDTH : room };
    const char *all[LINES];
    char address[32], time[32];
    explain(&p, s, now);
    text(address, sizeof address, "This Pi: %s", *now->address ? now->address : "no address");
    text(time, sizeof time, "Waiting for %u:%02u", now->seconds / 60, now->seconds % 60);
    int n = text(said, size, "%s:", p.title);
    for (int i = 0; i < p.count; i++) {
        all[i] = p.lines[i];
        if (*all[i]) n += text(said + n, size - n, " %s", all[i]);
    }
    all[p.count] = "";
    all[p.count + 1] = address;
    all[p.count + 2] = time;
    draw_message(c, p.title, all, p.count + LAST);
}
