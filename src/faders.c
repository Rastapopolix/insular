/* Faders: a 16n or a 16nx (CC 32 to 47), or anything else that sends CCs, on the settings, as Soft Wax's FADERS (Theo, 2026-12-30). Twenty-four links, a CC on any
 * channel to a setting each: a 16n's, and eight to learn. A fader moved with SAVE held is learnt. The same file in Achuma, Carpincho, Insular and Ferric: change it in all four.
 * Before it, each has: FD_TOP, how many it can set (0 is OFF; the numbers are saved, so FIXED: only add to the end); FD_0, the sixteen a power-on starts with;
 * fd_name(to), eleven letters at most; fd_set(to, v), v 0-127 over the setting's range; and host.c.
 * fd_heard is called in the sound's time, the rest from the main loop: the sound only writes fd_v and fd_new */
enum { FD_N = 24, FD_NONE = 120, FD_TRS = HOST_PORTS + 1, FD_KEPT = 1 + 2 * FD_N };
static unsigned char fd_cc[FD_N], fd_to[FD_N], fd_was[FD_N], fd_at, fd_from, fd_save;   /* the links (a CC of FD_NONE: free); each one's value as set, + 1; the page's; which port is heard: 0 any, a device's, FD_TRS; SAVE held on the page */
static volatile unsigned char fd_v[FD_N];                      /* each link's value as it came, + 1; 0: none yet */
static volatile unsigned short fd_new; static unsigned short fd_seen;   /* the last CC + 1, its value << 8 */
static unsigned char fd_nrpn[FD_TRS + 1]; static char fd_say[16];
static void fd_boot(void)
{
    int i; for (i = 0; i < FD_N; i++) { fd_cc[i] = (unsigned char)(i < 16 ? 32 + i : FD_NONE); fd_to[i] = i < 16 ? FD_0[i] : 0; fd_v[i] = fd_was[i] = 0; }
    for (i = 0; i <= FD_TRS; i++) fd_nrpn[i] = 0;
    fd_at = fd_from = fd_save = 0; fd_new = fd_seen = 0; fd_say[0] = 0;
}
/* a CC in, from: 0 the computer, 1-4 a device on the hub, FD_TRS. One that sends NRPNs (an Elektron's knobs) uses CC 6 and 38 for their values: from it, those are not faders */
static void fd_heard(int from, int cc, int v)
{
    int i; if (from < 0 || from > FD_TRS) from = 0;
    if (cc >= 98 && cc <= 101) fd_nrpn[from] = 1;
    if ((cc >= 98 && cc <= 101) || cc > 119 || cc < 0 || ((cc == 6 || cc == 38) && fd_nrpn[from]) || (fd_from && fd_from != from)) return;
    for (i = 0; i < FD_N; i++) if (fd_cc[i] == cc) fd_v[i] = (unsigned char)((v & 127) + 1);
    fd_new = (unsigned short)((cc + 1) | (v & 127) << 8);
}
static int fd_last(void) { return (fd_new & 255) - 1; }       /* the last CC; -1: none yet */
static char *fd_num(char *d, int v) { if (v > 99) *d++ = (char)('0' + v / 100); if (v > 9) *d++ = (char)('0' + v / 10 % 10); *d++ = (char)('0' + v % 10); *d = 0; return d; }
enum { FD_NOTHING, FD_MOVED, FD_LEARNT, FD_NO };
/* each picture. save: SAVE is held; here: the page of links is open; knob: what a knob set last, 0 none. Answers an FD_, its words in fd_say */
static int fd_frame(int save, int here, int knob)
{
    int i, at = -1, did = FD_NOTHING; const unsigned short n = fd_new;
    if (n != fd_seen) {
        const int cc = (n & 255) - 1; for (i = FD_N - 1; i >= 0; i--) if (fd_cc[i] == cc) at = i;
        fd_seen = n;
        if (save) {                                            /* learnt: on the page, by the link shown; anywhere else, for the setting a knob turned last */
            if (here) { if (at >= 0 && at != fd_at) fd_cc[at] = fd_cc[fd_at]; at = fd_at; }
            else if (!knob) { hw_put(fd_say, "TURN A KNOB 1ST", 15); did = FD_NO; }
            else { for (i = 0; i < FD_N && at < 0; i++) if (fd_cc[i] == FD_NONE || !fd_to[i]) at = i; for (i = 0; i < FD_N && at < 0; i++) if (fd_to[i] == knob) at = i; if (at < 0) at = fd_at; fd_to[at] = (unsigned char)knob; }
            if (did != FD_NO) { fd_cc[at] = (unsigned char)cc; fd_num(hw_put(fd_say, "LEARNT CC", 9), cc); did = FD_LEARNT; }
            for (i = 0; i < FD_N; i++) fd_was[i] = fd_v[i];
            return did;
        }
        if (here && at >= 0) fd_at = (unsigned char)at;
    }
    for (i = 0; i < FD_N; i++) {
        const unsigned char v = fd_v[i]; if (v == fd_was[i]) continue;
        fd_was[i] = v; if (!fd_to[i] || !v) continue;
        fd_set(fd_to[i], v - 1); { char *d = hw_put(fd_say, fd_name(fd_to[i]), 11); *d++ = ' '; fd_num(d, v - 1); } did = FD_MOVED;
    }
    return did;
}
static void fd_turn(int k, int d)                              /* the page's knobs: which link, its CC, what it sets, whose are heard */
{
    int v;
    if (!k) { v = fd_at + d; fd_at = (unsigned char)(v < 0 ? 0 : v > FD_N - 1 ? FD_N - 1 : v); }
    else if (k == 1) { v = fd_cc[fd_at] + d; fd_cc[fd_at] = (unsigned char)(v < 0 ? 0 : v > FD_NONE ? FD_NONE : v); fd_v[fd_at] = fd_was[fd_at] = 0; }
    else if (k == 2) { v = fd_to[fd_at] + d; fd_to[fd_at] = (unsigned char)(v < 0 ? 0 : v > FD_TOP - 1 ? FD_TOP - 1 : v); }
    else for (v = fd_from + (d > 0 ? 1 : -1); v >= 0 && v <= FD_TRS; v += d > 0 ? 1 : -1) if (!v || v == FD_TRS || pt_.name[v - 1][0]) { fd_from = (unsigned char)v; break; }
}
static const char *fd_whose(void) { return !fd_from ? "ANY" : fd_from == FD_TRS ? "TRS" : host_to(fd_from); }
static void fd_out(unsigned char *b) { int i; b[0] = fd_from; for (i = 0; i < FD_N; i++) { b[1 + 2 * i] = fd_cc[i]; b[2 + 2 * i] = fd_to[i]; } }
static void fd_in(const unsigned char *b, int n)
{
    int i; if (n < FD_KEPT) return;
    fd_from = b[0] <= FD_TRS ? b[0] : 0; for (i = 0; i < FD_N; i++) { fd_cc[i] = b[1 + 2 * i] <= FD_NONE ? b[1 + 2 * i] : FD_NONE; fd_to[i] = b[2 + 2 * i] < FD_TOP ? b[2 + 2 * i] : 0; }
}
