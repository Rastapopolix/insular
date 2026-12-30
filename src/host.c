/* What is on the USB port while it is a host: whose name is ready, or why not (Theo, 2026-12-29: an EP-40 played, and the screen only spoke of a crow).
 * The same file in Achuma, Carpincho, Insular and Ferric: change it in all four. The app says what the platform found: host_dev for each MIDI device, then
 * host_is. HOST_SCAN(i, b), if it is defined, writes line i of the platform's own report into b (24 letters), and answers 0 past the last */
enum { HOST_DEVS = 4, HOST_NAME = 12, HOST_COLS = 20 };
enum { HW_NONE, HW_HUB, HW_NOMIDI, HW_SLOW, HW_DEAD };            /* why nothing is ready: nothing there, an empty hub, no MIDI, low speed, no answer */
#ifndef HOST_SCAN
#define HOST_SCAN(i, b) ((void)(i), (void)(b), 0)
#endif
static struct { unsigned char n, crow, why, top, was_n, was_crow, was_why; char name[HOST_DEVS][HOST_NAME + 1], was[HOST_DEVS][HOST_NAME + 1]; } hw_;
static char *hw_put(char *d, const char *s, int most) { while (*s && most-- > 0) *d++ = *s++; while (most > -99 && d[-1] == ' ') d--; *d = 0; return d; }
static void host_dev(int i, const char *name) { if (i >= 0 && i < HOST_DEVS) hw_put(hw_.name[i], *name ? name : "MIDI DEVICE", HOST_NAME); }
static void host_is(int n, int crow, int why) { hw_.n = (unsigned char)(n > HOST_DEVS ? HOST_DEVS : n); hw_.crow = crow != 0; hw_.why = (unsigned char)why; }
/* The devices as somewhere to play to, or to hear from: ports 1 to 4, as Tessera's (its DEV 1-4). A device keeps its port from one power-on to the next, by pt_.id, a
 * number made of what it is, which is saved: the app gives each port its device (host_port), and puts one that comes back where it was. 0 is all of them */
enum { HOST_PORTS = 4 };
static struct { unsigned char id[HOST_PORTS]; char name[HOST_PORTS][9]; } pt_;             /* a name while it is there, else "" */
static void host_port(int p, const char *name) { if (p < 0 || p >= HOST_PORTS) return; if (*name) hw_put(pt_.name[p], name, 8); else pt_.name[p][0] = 0; }   /* eight letters: the platform's short name; "": nobody */
static const char *host_to(int to)                             /* 1-4: who is there, or DEV and its number */
{
    static char b[6]; if (to < 1 || to > HOST_PORTS) return "ALL"; if (pt_.name[to - 1][0]) return pt_.name[to - 1];
    hw_put(b, "DEV ", 3); b[3] = ' '; b[4] = (char)('0' + to); b[5] = 0; return b;
}
static const char *host_to4(int to)                            /* the same in four letters, for a box; two that look alike get their number */
{
    static char b[5]; int p, i, same = 0; if (to < 1 || to > HOST_PORTS) return "ALL";
    if (!pt_.name[to - 1][0]) { b[0] = 'D'; b[1] = 'E'; b[2] = 'V'; b[3] = (char)('0' + to); b[4] = 0; return b; }
    hw_put(b, pt_.name[to - 1], 4);
    for (p = 0; p < HOST_PORTS; p++) if (p != to - 1 && pt_.name[p][0]) { for (i = 0; i < 4 && pt_.name[p][i] == pt_.name[to - 1][i] && pt_.name[p][i]; i++) {} same |= i == 4; }
    if (same) b[3] = (char)('0' + to);
    return b;
}
static int host_step(int to, int d) { for (to += d; to > 0 && to <= HOST_PORTS; to += d) if (pt_.name[to - 1][0]) return to; return to ? -1 : 0; }   /* the next one there that way, from 0, all of them; -1: past the last */
static int host_end(void) { int to = HOST_PORTS; while (to && !pt_.name[to - 1][0]) to--; return to; }                /* the last one there */
/* a line for a list's foot or the monitor: twenty letters at most */
static const char *host_words(void)
{
    static const char *const WHY[5] = {"NOTHING PLUGGED IN", "A HUB, NO DEVICES", "NOT A MIDI DEVICE", "TOO SLOW FOR MIDI", "IT DOES NOT ANSWER"};
    static char b[24]; char *d = b;
    if (!hw_.n) return hw_.crow ? "CROW READY" : WHY[hw_.why % 5];
    if (hw_.crow) d = hw_put(d, "CROW, ", 5), *d++ = ' ';
    if (hw_.n == 1) d = hw_put(d, hw_.name[0], HOST_NAME); else { *d++ = (char)('0' + hw_.n); d = hw_put(d, " DEVICES", 8); }
    if (!hw_.crow) hw_put(d, " READY", 6);
    return b;
}
static int hw_same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static const char *hw_say(const char *name, const char *what)       /* a long name by its whole words, as far as they fit */
{
    static char b[16]; int n = 0, k = 9; while (name[n]) n++;
    if (n > 9) { while (k > 3 && name[k] != ' ') k--; if (k <= 3) k = 9; }
    hw_put(hw_put(b, name, k), what, 6); return b;
}
/* what has just come or gone, once; else 0. Fifteen letters at most */
static const char *host_news(int on)
{
    static const char *const WHY[5] = {0, 0, "USB: NO MIDI", "USB: TOO SLOW", "USB: NO ANSWER"}; const char *say = 0; int i, k;
    if (!on) hw_.n = hw_.crow = hw_.why = 0;
    for (i = 0; i < hw_.was_n; i++) { for (k = 0; k < hw_.n && !hw_same(hw_.was[i], hw_.name[k]); k++) {} if (k == hw_.n) say = hw_say(hw_.was[i], " GONE"); }
    if (hw_.was_crow && !hw_.crow) say = "CROW GONE";
    if (hw_.crow && !hw_.was_crow) say = "CROW READY";
    for (i = 0; i < hw_.n; i++) { for (k = 0; k < hw_.was_n && !hw_same(hw_.name[i], hw_.was[k]); k++) {} if (k == hw_.was_n) say = hw_say(hw_.name[i], " READY"); }
    if (!hw_.n && !hw_.crow && hw_.why != hw_.was_why && WHY[hw_.why % 5]) say = WHY[hw_.why % 5];
    hw_.was_n = hw_.n; hw_.was_crow = hw_.crow; hw_.was_why = hw_.why; for (i = 0; i < hw_.n; i++) hw_put(hw_.was[i], hw_.name[i], HOST_NAME);
    return on ? say : 0;
}
/* ABOUT's page while it is a host: the devices, then the scan, port by port. Line i into b (24 letters, HOST_COLS of them shown); 0 past the last */
static int host_line(int i, char *b)
{
    const int own = hw_.n + hw_.crow ? hw_.n + hw_.crow : 1; char *d = b;
    if (i < hw_.n) { *d++ = (char)('1' + i); *d++ = ' '; hw_put(d, hw_.name[i], HOST_NAME); return 1; }
    if (i < own) { hw_put(b, hw_.crow ? "CROW" : host_words(), HOST_COLS); return 1; }
    if (i == own) { *b = 0; return HOST_SCAN(0, b) ? (*b = 0, 1) : 0; }
    if (!HOST_SCAN((unsigned)(i - own - 1), b)) return 0;
    b[HOST_COLS] = 0; return 1;
}
enum { HOST_ROWS = 10 };
static int host_lines(void) { char b[25]; int n = 0; while (n < 48 && host_line(n, b)) n++; return n; }
static void host_turn(int d) { int most = host_lines() - HOST_ROWS, t = hw_.top + d; hw_.top = (unsigned char)(t > most ? (most > 0 ? most : 0) : t < 0 ? 0 : t); }      /* the knob that scrolls */
