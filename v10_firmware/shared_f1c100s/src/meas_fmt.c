#include "meas_if.h"
static char *u(char *o, uint64_t v) { char t[21]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n) *o++ = t[--n]; return o; }
static char *c(char *o, const char *s) { while (*s) *o++ = *s++; return o; }
static unsigned fin(char *o, char *e) { *e = 0; return (unsigned)(e - o); }
static char *scaled(char *e, uint64_t a, uint64_t unit, const char *suf)         /* 4 significant digits: integer part + up to 3 decimals, truncated */
{
    uint64_t ip = a / unit, fp = (a % unit) * 1000u / unit;
    e = u(e, ip); if (ip < 100) { *e++ = '.'; *e++ = (char)('0' + fp / 100u); if (ip < 10) { *e++ = (char)('0' + (fp / 10u) % 10u); *e++ = (char)('0' + fp % 10u); } else *e++ = (char)('0' + (fp / 10u) % 10u); }
    return c(e, suf);
}
unsigned meas_fmt_uv(char *o, int64_t uv)
{
    char *e = o; uint64_t a = uv < 0 ? (uint64_t)0 - (uint64_t)uv : (uint64_t)uv;
    if (uv < 0) *e++ = '-';
    if (a >= 1000000u) e = scaled(e, a, 1000000u, "V"); else if (a >= 1000u) e = scaled(e, a, 1000u, "mV"); else { e = u(e, a); e = c(e, "uV"); }
    return fin(o, e);
}
unsigned meas_fmt_ps(char *o, int64_t ps)
{
    char *e = o; uint64_t a = ps < 0 ? (uint64_t)0 - (uint64_t)ps : (uint64_t)ps;
    if (ps < 0) *e++ = '-';
    if (a >= 1000000000000ull) e = scaled(e, a, 1000000000000ull, "s"); else if (a >= 1000000000ull) e = scaled(e, a, 1000000000ull, "ms");
    else if (a >= 1000000u) e = scaled(e, a, 1000000u, "us"); else if (a >= 1000u) e = scaled(e, a, 1000u, "ns"); else { e = u(e, a); e = c(e, "ps"); }
    return fin(o, e);
}
unsigned meas_fmt_mhz(char *o, int64_t mhz)
{
    char *e = o; uint64_t a = mhz < 0 ? (uint64_t)0 - (uint64_t)mhz : (uint64_t)mhz;
    if (mhz < 0) *e++ = '-';
    if (a >= 1000000000ull) e = scaled(e, a, 1000000000ull, "MHz"); else if (a >= 1000000u) e = scaled(e, a, 1000000u, "kHz"); else if (a >= 1000u) e = scaled(e, a, 1000u, "Hz"); else { e = u(e, a); e = c(e, "mHz"); }
    return fin(o, e);
}
