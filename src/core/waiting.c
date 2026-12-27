// The words while there is no picture: what this Pi is waiting for, in plain English, and what somebody can do about it. desk.c draws them.
#include "core.h"
#include <string.h>

static void add(struct waiting *w, const char *s)
{
    if (w->count < WAITING_LINES) w->lines[w->count++] = s;
}

void waiting_words(struct waiting *w, const struct settings *s, const struct situation *now, char *said, size_t size)
{
    *w = (struct waiting){ .step = !now->port || !now->cable ? 0 : !*now->address ? 1 : !now->connected ? 2 : !now->complete ? 3 : 4 };
    if (*s->error) {
        const bool missing = !strncmp(s->error, "There is no vnc.txt", 19);    // see settings_read
        w->trouble = STUCK;
        w->title = missing ? "The settings file is missing" : "The settings file has a mistake";
        add(w, s->error);
        add(w, "");
        add(w, missing ? "Put the SD card into a computer, copy vnc.txt to it, and start again"
                       : "Put the SD card into a computer, correct vnc.txt, and start again");
    } else if (!now->port) {
        w->trouble = STUCK;
        w->title = "No wired network";
        add(w, s->wifi ? "This Pi has no Ethernet port that works, and this version has no Wi-Fi"
                       : "This Pi has no Ethernet port that works");
    } else if (!now->cable) {
        w->trouble = STUCK;
        w->title = "No network cable";
        add(w, s->wifi ? "This version has no Wi-Fi: plug in a network cable" : "Plug a cable into the Ethernet port");
    } else if (!*now->address) {
        w->title = "Waiting for a network address";
        add(w, "The network has not given this Pi an address yet");
    } else if (now->connected) {
        w->title = "Connected";
        add(w, now->server);
        add(w, now->complete ? "Its picture is ready" : "Its first picture is on the way");
    } else {
        w->title = *now->server ? "Waiting for the remote screen" : "Looking for a screen to show";
        if (*now->server) add(w, now->server);
        add(w, *now->reason ? now->reason : *now->server ? "Connecting" : "Asking the network for VNC servers");
        w->trouble = *now->reason ? AGAIN : NO_TROUBLE;
    }
    if (s->idle_dns && !*s->error) add(w, "\"dns\" in vnc.txt needs a fixed address");
    if (s->start && !*s->error) add(w, "\"start\" in vnc.txt does nothing in this version");
    int n = text(said, size, "%s:", w->title);
    for (int i = 0; i < w->count; i++)
        if (*w->lines[i]) n += text(said + n, size - n, " %s", w->lines[i]);
}
