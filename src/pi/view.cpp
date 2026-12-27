// The viewer. Two things take turns. The connection: it finds the server, logs in, puts what comes on the monitor, and when that ends,
// whatever the reason, it begins again; it never gives up. And the main loop: keyboard and mouse, and once a second the network, the
// waiting screen and the panel. Nobody else works while one of them draws.
#include "pi.h"
#include <circle/bcmrandom.h>
#include <circle/bcmwatchdog.h>
#include <circle/cputhrottle.h>
#include <circle/memory.h>
#include <circle/sched/scheduler.h>
#include <circle/timer.h>
#include <stdlib.h>
#include <string.h>

#define LARGEST (7680 * 4320)                                  // pixels of a remote screen

static struct settings conf;
static struct network network;                                 // as it was a moment ago
static struct rfb vnc;                                         // vnc.ready: connected
static struct scale scale;
static uint32_t *picture;                                      // the server's screen as it sent it
static char server[160], reason[200], own[16];                 // whom we show, why we do not, and our address when we connected
static struct found chosen, last;                              // with "find": the server that we try, and the one that we showed
static const char *stop;                                       // why the connection has to end
static char told[400];                                         // what the waiting screen said last
static uint64_t began, since, heard, asked, retry, resized;    // times: this program began, and the wait or the connection; the server's
static bool drawn, complete, stats;                            // ... last sign of life, our question for one; the next try; its new size
static int sizes;                                              // how many the server's screen has had within one update
static int64_t missing;                                        // pixels that a picture still lacks before it is complete
static uint64_t rested;                                        // us that nobody had anything to do

// drawn: the monitor shows the server's screen, and no longer the message. complete: what comes in is drawn at once. After a start or a
// new size it waits until all of it is there: no blinking, no half pictures.

static uint64_t ms(void) { return CTimer::GetClockTicks64() / 1000; }           // now() turns over after 49 days
static bool after(uint64_t t) { return ms() >= t; }

// ---- the panel: how busy this Pi is

static struct load load;

static unsigned memory_used(void)                              // in KB
{
    CMemorySystem *m = CMemorySystem::Get();
    return (m->GetMemSize() - m->GetHeapFreeSpace(HEAP_LOW) - m->GetHeapFreeSpace(HEAP_HIGH)) >> 10;
}

static void measure(void)
{
    static uint64_t then, old_rested, old_bytes;
    const uint64_t past = ms() - then, rest = (rested - old_rested) / 1000;
    load.cpu = past > rest ? 100 - (unsigned)(rest * 100 / past) : 0;
    load.celsius = CCPUThrottle::Get()->GetTemperature();
    load.used = memory_used() >> 10;
    load.memory = CMemorySystem::Get()->GetMemSize() >> 20;
    load.rate = past ? (net_bytes() - old_bytes) / past : 0;   // KB/s
    then += past, old_rested = rested, old_bytes = net_bytes();
}

static struct rect panel(void)
{
    const struct rect r = desk_panel_place(&screen);
    if (drawn && complete) {                                   // it is made of glass: first what is behind it
        int x, y, right, end;
        scale_back(&scale, r.x, r.y, &x, &y);
        scale_back(&scale, r.x + r.w, r.y + r.h, &right, &end);
        for (int i = r.y; i < r.y + r.h; i++) memset(screen.px + (size_t)i * screen.w + r.x, 0, r.w * sizeof *screen.px);
        scale_draw(&scale, picture, screen.px, screen.w, { x, y, right - x + 1, end - y + 1 });
    }
    desk_panel(&screen, &load);
    return r;
}

// ---- the monitor

static void show(struct rect r)                                // the panel is in it before anybody sees it: no blinking
{
    static struct rect p;                                      // where the panel is, once it was there
    bool behind = !p.w || (r.x < p.x + p.w && p.x < r.x + r.w && r.y < p.y + p.h && p.y < r.y + r.h);
    if (stats && behind) p = panel();
    screen_show(r);
}

static void show_all(void)
{
    memset(screen.px, 0, (size_t)screen.w * screen.h * sizeof *screen.px);
    scale_draw(&scale, picture, screen.px, screen.w, (struct rect){ 0, 0, vnc.w, vnc.h });
    show((struct rect){ 0, 0, screen.w, screen.h });
}

static struct desk desk;
static struct canvas still;                                    // the desktop without what moves
static bool there;                                             // the desktop is on the monitor. When a connection ends, the last picture stays until the next second
static bool starting;                                          // the first seconds: the cat, and not yet the desktop

static const struct canvas *wall(int step, bool trouble)       // a picture for what goes on
{
#ifdef WIFI
    static const struct { const uint8_t *at, *end; } art[] = { { art_alone, art_end } };       // the others show a network port, or a cable
    const int i = 0;
#else
    static const struct { const uint8_t *at, *end; } art[] = { { art_cable, art_look }, { art_look, art_connect }, { art_connect, art_end } };
    const int i = step == 3 ? 2 : step == 0 && trouble ? 0 : 1;
#endif
    static struct canvas ready[sizeof art / sizeof *art];
    struct canvas *c = &ready[i];
    static uint32_t *room;                                     // for all of them at once: then the memory in use does not grow later
    const size_t pixels = (size_t)screen.w * screen.h;
    if (!room) room = (uint32_t *)malloc(sizeof art / sizeof *art * pixels * sizeof *room);
    if (!c->w) {                                               // each is unpacked once, when it is needed
        *c = { room ? room + i * pixels : NULL, screen.w, screen.h };
        if (c->px && !paint_picture(c, art[i].at, art[i].end - art[i].at)) c->px = NULL;
    }
    return c->px ? c : NULL;
}

static void move(void)                                         // several times a second while there is no picture
{
    struct rect r[2] = { { 0, 0, screen.w, screen.h }, { 0, 0, 0, 0 } };
    if (starting) desk_start(&screen, (unsigned)(ms() - began));
    else desk_move(&screen, &still, &desk, now(), &r[0], &r[1]);
    for (struct rect &one : r) if (one.w) screen_show(one);
}

static void waiting(void)
{
    static struct situation s;
    char said[sizeof told];
#ifdef WIFI
    s = { network.wifi, "", "", "", vnc.ready, (unsigned)((ms() - since) / 1000) };
#else
    bool cable = network.cable || ms() - began < 5000;         // the port needs some seconds to see that there is one
    s = { network.port, cable, "", "", "", vnc.ready, (unsigned)((ms() - since) / 1000) };
#endif
    text(s.address, sizeof s.address, "%s", network.address);
    text(s.server, sizeof s.server, "%s", server);
    text(s.reason, sizeof s.reason, "%s", reason);
    waiting_words(&desk.words, &conf, &s, said, sizeof said);
    starting = !*s.address && desk.words.trouble != STUCK && ms() - began < 5000;
    if (starting && !stats) return move();
    starting = false;
    if (!still.px) still = { (uint32_t *)malloc((size_t)screen.w * screen.h * sizeof *still.px), screen.w, screen.h };
    desk.wall = wall(desk.words.step, desk.words.trouble == STUCK);
    desk.address = s.address;
    desk.seconds = s.seconds;
    desk_draw(&screen, &desk);
    if (still.px) {
        memcpy(still.px, screen.px, (size_t)screen.w * screen.h * sizeof *still.px);
        struct rect a, b;
        desk_move(&screen, &still, &desk, now(), &a, &b);
    }
    show({ 0, 0, screen.w, screen.h });
    there = still.px;
    if (strcmp(said, told)) say("on the screen: %s", strcpy(told, said));              // once, and when it is really there
}

// ---- what the VNC client needs from us

static bool go_on(void)                                        // before each wait for the server. false: it is over
{
    static uint64_t bytes;
    if (bytes != net_bytes()) bytes = net_bytes(), heard = ms();
    if (!vnc.ready && after(since + 10000)) stop = "it takes too long to log in";
    if (vnc.ready && after(heard + 12000)) stop = "the server stopped answering";
    if (stop) return false;
    if (vnc.ready && after(heard + 4000) && after(asked + 4000)) {                     // nothing moves on its screen, or it is gone:
        asked = ms();                                                                  // ask for one pixel
        rfb_ask(&vnc, false, (struct rect){ 0, 0, 1, 1 });
    }
    return true;
}

static bool host_read(void *, void *to, size_t n) { return net_read(to, n, go_on); }

static bool host_write(void *, const void *from, size_t n)
{
    const char *why = net_write(from, n);
    if (why && !stop) stop = why;
    return !why;
}

static void host_random(void *, void *to, size_t n)
{
    CBcmRandomNumberGenerator source;
    for (uint8_t *p = (uint8_t *)to; n--;) *p++ = source.GetNumber() >> 8;
}

static uint32_t *host_size(void *, int w, int h)
{
    let_others();                                              // first: all is still as it was. A server may send thousands of sizes
    if (!vnc.ready) sizes = 0;
    if (++sizes > 50) {
        stop = "the size of its screen changes without end";
        return NULL;
    }
    if ((int64_t)w * h > LARGEST || !scale_init(&scale, w, h, screen.w, screen.h)) return NULL;
    memset(picture, 0, (size_t)w * h * sizeof *picture);
    missing = (int64_t)w * h;
    complete = false;
    resized = ms();
    return picture;
}

static void host_drawn(void *, struct rect r)
{
    if (complete) show(scale_draw(&scale, picture, screen.px, screen.w, r));
    else missing -= (int64_t)r.w * r.h;
    let_others();
}

static void host_updated(void *)
{
    sizes = 0;
    if (complete || (missing > 0 && !after(resized + 5000))) return;
    complete = drawn = true;
    there = false;
    *told = 0;
    show_all();
    say("PICTURE on the screen: %s, \"%s\", %dx%d shown as %dx%d", server, vnc.name, vnc.w, vnc.h, scale.dw, scale.dh);
}

// ---- the connection

static bool choose(uint8_t address[4], int *port)              // vnc.txt names a server, or says "find" or "find NAME"
{
    struct found f[17];
    *port = conf.port;
    if (strncmp(conf.server, "find", 4) || (conf.server[4] && conf.server[4] != ' ')) {
        text(server, sizeof server, "%s:%d", conf.server, conf.port);
        if (net_lookup(conf.server, address)) return true;
        text(reason, sizeof reason, "There is no computer with this name");
        return false;
    }
    const char *name = conf.server[4] ? conf.server + 5 : "";
    int count = net_servers(name, f, 16);
    if (last.port) f[count++] = last;                          // nobody announces a server now? Then where it was
    for (int i = 0; i < count; i++) {
        if (*name && !find_same_name(name, f[i].name)) continue;
        chosen = f[i];
        memcpy(address, chosen.address, 4);
        *port = chosen.port;
        text(server, sizeof server, "%s (%d.%d.%d.%d:%d)", chosen.name, address[0], address[1], address[2], address[3], *port);
        return true;
    }
    *server = 0;
    if (count) text(reason, sizeof reason, "There is \"%s\", but not \"%s\"", f[0].name, name);
    else text(reason, sizeof reason, "No VNC server has announced itself on this network yet. Not every one does that: "
                                     "then write its address into vnc.txt");
    return false;
}

static bool log_in(void)                                       // false: no connection, see reason
{
    static const struct rfb_host host = { NULL, host_read, host_write, host_random, host_size, host_drawn, host_updated };
    uint8_t address[4];
    int port;
    retry = ms() + 2000;
    if (!choose(address, &port)) return false;
    const char *why = net_connect(address, port);
    if (!why) {
        uint64_t waiting_since = since;
        stop = NULL;
        since = ms();                                          // for go_on()
        if (rfb_start(&vnc, &host, conf.user, conf.password)) return true;
        since = waiting_since;
        net_close();
        bool silent = vnc.refused && !vnc.answered && stop;    // it has the password, and said nothing until our patience was over
        if (silent) text(vnc.error, sizeof vnc.error, "The server got the password, but gives no answer");
        retry = ms() + (vnc.refused && !silent ? 30000 : 2000);        // many servers lock out who tries too often
    }
    if (why || *vnc.error) text(reason, sizeof reason, "%s", why ? why : vnc.error);
    else text(reason, sizeof reason, "It does not speak VNC with us: %s", stop ? stop : "it closed the connection");
    return false;
}

static void stay_connected(void)                               // until it is over
{
    *reason = 0;
    last = chosen;
    since = ms();
    text(own, sizeof own, "%s", network.address);
    say("connected to %s, \"%s\"%s", server, vnc.name, conf.view_only ? ", view only" : "");
    while (rfb_message(&vnc)) { }
    const char *why = stop ? stop : *vnc.error ? vnc.error : "the server closed the connection";
    say("connection to %s ended after %u s: %s", server, (unsigned)((ms() - since) / 1000), why);
    text(reason, sizeof reason, "%c%s", *why >= 'a' && *why <= 'z' ? *why - 32 : *why, why + 1);
    rfb_end(&vnc);
    net_close();
    drawn = false;
    since = ms();
    retry = since + 1000;
}

static void look(void)                                         // at the network port, and says what has changed
{
#ifdef WIFI
    static const char *const words[] = { "starts", "has no files on the card", "its chip does not answer", "looks for it", "is not there",
                                         "has no WPA2", "joins", "refuses us", "joined" };
    static struct network old = { WIFI_STARTS, false, "?" };
    network = net_state();
    if (*conf.wifi && (network.wifi != old.wifi || strcmp(network.address, old.address)))
        say("network: Wi-Fi \"%s\": %s, address %s", conf.wifi, words[network.wifi], *network.address ? network.address : "none");
#else
    static struct network old = { false, false, "?" };
    network = net_state();
    if (network.cable != old.cable || strcmp(network.address, old.address))
        say("network: %s, cable %s, address %s", network.port ? "Ethernet" : "no Ethernet port", network.cable ? "in" : "out",
            *network.address ? network.address : "none");
#endif
    old = network;
}

class Connection : public CTask
{
public:
    Connection(void) : CTask(256 * 1024) { SetName("vnc"); }
    void Run(void) override
    {
        for (;; let_others(20)) {
            look();
            if (*conf.error || !network.cable || !*network.address || !after(retry)) continue;
            char before[sizeof reason];
            text(before, sizeof before, "%s", reason);
            if (log_in()) stay_connected();
            else if (strcmp(before, reason)) say("no picture: %s%s%s", server, *server ? ": " : "", reason);
        }
    }
};

// ---- keyboard and mouse

static bool controls(void) { return vnc.ready && drawn && !conf.view_only; }

static void send_key(void *, uint32_t keysym, bool down)
{
    if (controls()) rfb_key(&vnc, keysym, down);
}

static void send_pointer(void *, int x, int y, int buttons)
{
    if (!controls()) return;
    scale_back(&scale, x, y, &x, &y);
    rfb_pointer(&vnc, x, y, buttons);
}

static void turn_stats(void *)
{
    stats = !stats;
    if (stats) {
        measure();
        say("CPU %u%%, %u C, RAM %u/%u MB, NET %u KB/s; %u KB used", load.cpu, load.celsius, load.used, load.memory, load.rate, memory_used());
    }
    if (drawn && complete) show_all();
    else if (!drawn) waiting();
}

// ---- the main loop

#ifdef WIFI
#define GONE "the Wi-Fi network is gone"
#else
#define GONE "the network cable is out"
#endif

static void every_second(void)
{
    static int offline;
    static CBcmWatchdog watchdog;
    watchdog.Start(15);                                        // if this program ever hangs, the Pi starts again
    CCPUThrottle::Get()->SetOnTemperature();
    look();
    offline = network.cable && !strcmp(network.address, own) ? 0 : offline + 1;
    if (vnc.ready && offline >= 3) stop = network.cable ? "the address of this Pi has changed" : GONE;
    if (stats) measure();
    if (!drawn) waiting();
    else if (stats) screen_show(panel());
}

static boolean rests(CTask *, const char *name, TTaskState state, TTaskFlags flags, void *)
{
#ifdef WIFI                                                    // these ask again and again, too. What they wait for comes with an interrupt
    static const char *const these[] = { "wifi", "wifireader", "wifitimer", "wpa_supplicant" };
    for (const char *one : these) if (!strcmp(name, one)) return TRUE;
#endif
    return state != TaskStateReady || flags == TaskFlagRunning || !strcmp(name, "net");    // that one always looks for more
}

void view(const struct settings *s)
{
    static struct keys keys;
    static struct mouse mouse;
    conf = *s;
    stats = s->stats;
    keys.key = send_key, keys.stats = turn_stats, mouse.send = send_pointer;
    if (!keys_init(&keys, s->keyboard)) {
        if (!*conf.error) text(conf.error, sizeof conf.error, "vnc.txt: there is no keyboard \"%s\"", s->keyboard);
        say("%s", conf.error);
        keys_init(&keys, "us");
    }
#ifdef WIFI
    if (*conf.wifi && !*conf.error && !wifi_country(conf.wifi_country)) {
        text(conf.error, sizeof conf.error, "vnc.txt: there are no radio rules for wifi_country = %s. Great Britain is GB", conf.wifi_country);
        say("%s", conf.error);
        *conf.wifi = 0;
    }
#endif
    picture = (uint32_t *)CMemorySystem::HeapAllocate((size_t)LARGEST * sizeof *picture, HEAP_ANY);
    while (!picture || !screen_open(s->width, s->height)) {
        say("monitor: there is no memory for the picture");
        let_others(10000);
    }
    say("monitor: %dx%d", screen.w, screen.h);
    mouse_monitor(&mouse, screen.w, screen.h);
    since = began = ms();
    net_start(s);
    usb_start(&keys);
    new Connection;
    uint64_t second = ms(), moved = second, moving = second + 50;
    for (int quiet = 0;; quiet++) {
        if (usb_events(&keys, &mouse)) quiet = 0;
        keys_repeat(&keys, now());
        if (mouse.moved && after(moved + 8)) {                 // a good mouse tells 1000 moves each second; 125 look the same
            mouse_flush(&mouse);
            moved = ms();
            quiet = 0;
        }
        if (!drawn && (starting || there) && after(moving)) {
            move();
            moving = ms() + 50;
            quiet = 0;
        }
        if (after(second)) {
            every_second();
            second += (ms() - second) / 1000 * 1000 + 1000;
            quiet = 0;
        }
        let_others();
        if (quiet < 4 || !CScheduler::Get()->EnumerateTasks(rests, NULL)) continue;    // a packet goes through several hands
        uint64_t start = CTimer::GetClockTicks64();
        net_sleep();
        rested += CTimer::GetClockTicks64() - start;
        quiet = 0;
    }
}
