// USB mice, tablets and touch screens. A report descriptor (HID 1.11, chapter 6.2.2) says what each bit of a device's reports is;
// this finds the bits that matter for pointing, and then reads them. Both come from whatever somebody plugged in.
#include "core.h"

// The items of a descriptor, without their size
enum { INPUT = 0x80, FEATURE = 0xb0, COLLECTION = 0xa0, END_COLLECTION = 0xc0, USAGE = 0x08, USAGE_MIN = 0x18, USAGE_MAX = 0x28,
       USAGE_PAGE = 0x04, LOGICAL_MIN = 0x14, LOGICAL_MAX = 0x24, REPORT_SIZE = 0x74, REPORT_ID = 0x84, REPORT_COUNT = 0x94,
       PUSH = 0xa4, POP = 0xb4 };
enum { CONSTANT = 1, VARIABLE = 2, RELATIVE = 4, NULL_STATE = 64 };            // flags of an Input item

// Usages, from the HID Usage Tables: their page is in the upper half
enum { POINTER = 0x00010001, MOUSE = 0x00010002, X = 0x00010030, Y = 0x00010031, WHEEL = 0x00010038,
       BUTTON = 0x00090001,                                    // the left one; the right one and the middle one follow
       AC_PAN = 0x000c0238,                                    // the wheel turned sideways
       DIGITIZER = 0x000d0001,                                 // up to WHITE_BOARD: a pen, a light pen, and these
       TOUCH_SCREEN = 0x000d0004, TOUCH_PAD = 0x000d0005, WHITE_BOARD = 0x000d0006, TIP_SWITCH = 0x000d0042,
       DEVICE_MODE = 0x000d0052 };                             // a driver can choose what the device sends

#define LONGEST (16384 * 8)                                    // bits of a report: as many as Linux takes

// struct hid_pointer has room for less than a device may say. So here
// - "bit" counts as if all reports lay behind each other, LONGEST bits each: many mice tell their movement in one report, and the
//   buttons and the wheel in another (all that began as Nordic's example). "report" is the one with the movement;
// - "bytes" is the length of the longest report, whatever is in it: a USB request has to be that long. One that is too short for
//   what comes is an error, and then the port does not listen to this device any more;
// - "count" is 0 in x and y when a value outside of the range means "nowhere" (null state), and in touch when there is no place
//   without a touch: a pen hovers before it touches, a finger does not.

struct item { int tag, bits; uint32_t data; };
struct globals {                                               // what holds from item to item until it changes
    uint32_t page, size, count, report, high;
    int32_t low;
    int high_bits;                                             // only "low" tells whether "high" has a sign
};
struct usages { uint32_t first, last; bool whole; };           // whole: it was written with its page
struct parser {
    const uint8_t *at;
    size_t left;
    struct globals now, saved[4];                              // as many as Linux has room for
    int saves, depth;                                          // depth: how many collections are open
    uint32_t thing;                                            // what the outermost of them is, or 0
    struct usages usage[32];                                   // of the values in the next main item
    int usages;
    uint32_t from, flags;                                      // from: the last USAGE_MIN; flags: of the Input item we are at,
    int bit, bits[256];                                        // whose values begin at this bit; bits: of each report, so far
    bool modes;                                                // there was a DEVICE_MODE
};

static int32_t with_sign(uint32_t v, int bits)                 // a number of so many bits; 0 bits: it has no sign
{
    uint32_t sign = bits ? 1u << (bits - 1) : 0;
    return (int32_t)((v ^ sign) - sign);
}

static bool next_item(struct parser *p, struct item *i)
{
    static const uint8_t sizes[] = { 0, 1, 2, 4 };
    if (!p->left) return false;
    int head = *p->at;
    size_t size = sizes[head & 3];
    if (head == 0xfe) size = p->left > 1 ? 2u + p->at[1] : p->left;            // a "long item": nobody has given it a use yet
    if (size >= p->left) return false;
    *i = (struct item){ .tag = head & 0xfc, .bits = (int)size * 8 };
    for (size_t n = 0; n < size && n < 4; n++) i->data |= (uint32_t)p->at[1 + n] << 8 * n;
    p->at += 1 + size;
    p->left -= 1 + size;
    return true;
}

static uint32_t with_page(const struct parser *p, uint32_t usage) { return p->now.page << 16 | (usage & 0xffff); }

static void add_usages(struct parser *p, uint32_t first, uint32_t last, bool whole)
{
    if (!whole) first = with_page(p, first), last = with_page(p, last);
    if (first > last || p->usages == sizeof p->usage / sizeof *p->usage) return;
    p->usage[p->usages++] = (struct usages){ first, last, whole };
}

static void last_page(struct parser *p)                        // a page that comes after its usages counts for them, too
{
    for (int i = p->usages - 1; i >= 0; i--) {
        struct usages *u = &p->usage[i];
        if (u->whole) continue;
        if (u->first == with_page(p, u->first)) return;
        u->first = with_page(p, u->first);
        u->last = with_page(p, u->last);
    }
}

static bool remember(struct parser *p, const struct item *i)   // what is said about the next main items. false: it makes no sense
{
    struct globals *g = &p->now;
    switch (i->tag) {
    case USAGE_PAGE: g->page = i->data; break;
    case LOGICAL_MIN: g->low = with_sign(i->data, i->bits); break;
    case LOGICAL_MAX: g->high = i->data, g->high_bits = i->bits; break;
    case REPORT_SIZE: g->size = i->data; break;
    case REPORT_COUNT: g->count = i->data; break;
    case REPORT_ID: g->report = i->data; return i->data <= 255;
    case PUSH:
        if (p->saves == sizeof p->saved / sizeof *p->saved) return false;
        p->saved[p->saves++] = *g;
        break;
    case POP:
        if (!p->saves) return false;
        *g = p->saved[--p->saves];
        break;
    case USAGE: add_usages(p, i->data, i->data, i->bits > 16); break;
    case USAGE_MIN: p->from = i->data; break;
    case USAGE_MAX: add_usages(p, p->from, i->data, i->bits > 16); break;
    }
    return true;
}

static bool add_bits(struct parser *p)                         // to the report that has these values. false: it is too long
{
    int *bits = &p->bits[p->now.report];
    if (p->now.count > LONGEST / p->now.size) return false;
    int more = (int)(p->now.size * p->now.count);
    p->bit = *bits ? *bits : p->now.report ? 8 : 0;            // it begins with its number, if it has one
    if (p->bit + more > LONGEST) return false;
    *bits = p->bit + more;
    return true;
}

static int which(const struct parser *p, uint32_t usage)       // of the values has this usage? -1: none
{
    uint32_t n = 0;
    for (int i = 0; i < p->usages; i++) {
        uint32_t first = p->usage[i].first, more = p->usage[i].last - first, room = p->now.count - 1 - n;
        if (usage >= first && usage - first <= more) return usage - first <= room ? (int)(n + usage - first) : -1;
        if (more >= room) return -1;                           // more usages than values: the rest means nothing
        n += more + 1;
    }
    return -1;
}

static bool next_input(struct parser *p)                       // on to the next values in a report. false: there are no more
{
    struct item i;
    p->usages = 0, p->from = 0;
    while (next_item(p, &i)) {
        if (i.tag & 0x0c) {                                    // not a main item
            if (!remember(p, &i)) return false;
            continue;
        }
        last_page(p);
        bool values = p->now.size && p->now.count;
        if (i.tag == INPUT && values) {
            p->flags = i.data;
            return add_bits(p);
        }
        if (i.tag == FEATURE && values && which(p, DEVICE_MODE) >= 0) p->modes = true;
        if (i.tag == COLLECTION && !p->depth++) p->thing = p->usages ? p->usage[0].first : 0;
        if (i.tag == END_COLLECTION && p->depth && !--p->depth) p->thing = 0;
        p->usages = 0, p->from = 0;
    }
    return false;
}

static bool is_mouse(const struct parser *p) { return p->thing == POINTER || p->thing == MOUSE; }

// Are these values more than padding, and do they belong to something that points? A touch pad does not: its places are not those
// of the screen, and until somebody asks for them it says that it is a mouse.
static bool points(const struct parser *p)
{
    bool digitizer = p->thing >= DIGITIZER && p->thing <= WHITE_BOARD && p->thing != TOUCH_PAD;
    return (is_mouse(p) || digitizer) && (p->flags & (CONSTANT | VARIABLE)) == VARIABLE && p->now.size <= 32;
}

static int position(const struct parser *p, int n)             // of the n-th of the values
{
    return (int)p->now.report * LONGEST + p->bit + n * (int)p->now.size;
}

static bool take(struct hid_field *f, const struct parser *p, uint32_t usage)
{
    int n = which(p, usage);
    if (f->bits || n < 0) return false;                        // the first one counts: of ten fingers, too
    *f = (struct hid_field){ .bit = position(p, n), .bits = (int)p->now.size, .count = 1, .low = p->now.low,
                             .high = with_sign(p->now.high, p->now.low < 0 ? p->now.high_bits : 0) };
    return true;
}

static void take_all(struct hid_pointer *h, const struct parser *p)
{
    struct hid_field *b = &h->buttons;
    bool relative = p->flags & RELATIVE, null = p->flags & NULL_STATE;
    if (take(&h->x, p, X)) h->absolute = !relative, h->x.count = !null;
    if (take(&h->y, p, Y)) h->y.count = !null;
    if (take(&h->touch, p, TIP_SWITCH)) h->touch.count = p->thing != TOUCH_SCREEN;
    if (relative) take(&h->wheel, p, WHEEL), take(&h->sideways, p, AC_PAN);
    take(b, p, BUTTON);
    for (int n; b->bits && b->count < 32 && (n = which(p, BUTTON + b->count)) >= 0; b->count++)
        if (b->bits != (int)p->now.size || b->bit + b->count * b->bits != position(p, n)) break;
}

static void take_report(struct hid_pointer *h, const uint8_t *descriptor, size_t n, int report)    // what h does not have yet
{
    struct parser p = { .at = descriptor, .left = n };
    while (next_input(&p))
        if ((int)p.now.report == report && points(&p)) take_all(h, &p);
    for (int i = 0; i < 256; i++)
        if ((p.bits[i] + 7) / 8 > h->bytes) h->bytes = (p.bits[i] + 7) / 8;
}

// The report with the movements or the places; -1: none. A device may have several, for different drivers. Without one
// - a touch screen sends its fingers, but if it has a DEVICE_MODE and can speak as a mouse, it does that;
// - most tablets speak as a mouse that knows places.
// Of the others, the first one is as good as any.
static int report_with_place(const uint8_t *descriptor, size_t n)
{
    struct parser p = { .at = descriptor, .left = n };
    int x = -1, y = -1;                                        // the last report that has one
    int first = -1, finger = -1, mouse = -1;
    bool places = false;                                       // it is a mouse that knows places
    while (next_input(&p)) {
        bool has_x = points(&p) && which(&p, X) >= 0, has_y = points(&p) && which(&p, Y) >= 0;
        if (has_x) x = (int)p.now.report;
        if (has_y) y = (int)p.now.report;
        if ((!has_x && !has_y) || x != y) continue;
        if (first < 0) first = x;
        if (finger < 0 && p.thing == TOUCH_SCREEN) finger = x;
        bool place = !(p.flags & RELATIVE);
        if (is_mouse(&p) && (mouse < 0 || (place && !places))) mouse = x, places = place;
    }
    if (finger >= 0) return p.modes && mouse >= 0 ? mouse : finger;
    return places ? mouse : first;
}

static int report_with_buttons(const uint8_t *descriptor, size_t n)
{
    struct parser p = { .at = descriptor, .left = n };
    while (next_input(&p))
        if (points(&p) && is_mouse(&p) && which(&p, BUTTON) >= 0) return (int)p.now.report;
    return -1;
}

bool hid_parse(struct hid_pointer *h, const uint8_t *descriptor, size_t n)
{
    int report = report_with_place(descriptor, n);
    *h = (struct hid_pointer){ 0 };
    if (report < 0) return false;
    h->report = report;
    take_report(h, descriptor, n, report);
    if (h->buttons.bits || h->touch.bits) return true;
    report = report_with_buttons(descriptor, n);
    if (report >= 0) take_report(h, descriptor, n, report);
    return true;
}

struct report {
    const uint8_t *at;
    size_t n;
    int number;
    bool cut;                                                  // it ends before something that we want from it
};

static bool has(const struct report *r, const struct hid_field *f) { return f->bits && f->bit / LONGEST == r->number; }

static int64_t value(struct report *r, const struct hid_field *f, int n)           // the n-th in a row; 0: not in this report
{
    uint32_t v = 0;
    if (!has(r, f)) return 0;
    size_t bit = (size_t)(f->bit % LONGEST + n * f->bits);
    for (int i = 0; i < f->bits; i++, bit++) {
        if (bit / 8 < r->n) v |= (uint32_t)(r->at[bit / 8] >> bit % 8 & 1) << i;
        else r->cut = true;
    }
    return f->low < 0 ? with_sign(v, f->bits) : (int64_t)v;
}

static bool place(struct report *r, const struct hid_field *f, int *at, int *end)  // at: 0 to end. false: nowhere
{
    int64_t v = value(r, f, 0), low = f->low, high = low < 0 ? f->high : (int64_t)(uint32_t)f->high;
    if (!has(r, f) || high <= low || (!f->count && (v < low || v > high))) return false;
    v = v < low ? low : v > high ? high : v;
    int half = high - low > INT32_MAX;                         // the whole range of 32 bits does not fit into an int
    *at = (int)((v - low) >> half);
    *end = (int)((high - low) >> half);
    return true;
}

bool hid_read(const struct hid_pointer *h, const uint8_t *report, size_t n, struct mouse *m)
{
    static const uint8_t vnc[] = { 1, 4, 2 };                  // USB counts left, right, middle
    if (!h->bytes || !n) return false;
    struct report r = { .at = report, .n = n, .number = h->report ? *report : 0 };
    bool clicks = has(&r, &h->buttons) || has(&r, &h->touch), touch = value(&r, &h->touch, 0);
    if (!clicks && !has(&r, &h->x)) return false;

    int buttons = clicks ? touch : m->buttons, wheel = (int)value(&r, &h->wheel, 0), sideways = (int)value(&r, &h->sideways, 0);
    for (int i = 0; i < 3 && i < h->buttons.count; i++)
        if (value(&r, &h->buttons, i)) buttons |= vnc[i];
    if (!h->absolute) {
        int dx = (int)value(&r, &h->x, 0), dy = (int)value(&r, &h->y, 0);
        if (!r.cut) mouse_moved(m, dx, dy, buttons, wheel, sideways);
        return !r.cut;
    }
    int x = 0, end_x = 0, y = 0, end_y = 0;
    bool has_x = place(&r, &h->x, &x, &end_x), has_y = place(&r, &h->y, &y, &end_y);
    if (r.cut) return false;
    // A finger that has gone is nowhere. A pen hovers before it touches, and may say 0, 0 when it goes away. There is a bit for
    // that, "In Range", but some tablets use it the other way round.
    bool gone = h->touch.bits && !touch && (!h->touch.count || (!x && !y));
    if (has_x && has_y && !gone) mouse_placed(m, x, end_x, y, end_y, buttons, wheel, sideways);
    else mouse_moved(m, 0, 0, buttons, wheel, sideways);
    return true;
}
