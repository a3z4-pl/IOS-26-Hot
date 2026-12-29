/* Diagnostyka SpringBoard: plik /private/var/local/drzewo-start = 1,6 s po otwarciu Centrum zapisz raz drzewo warstw okna do drzewo.txt (klasa, rozmiar, filtry, tło) */
static int d_f, d_n;
static const char *d_nap(ob o) { return o ? ((const char *(*)(ob, ob))c_msg)(o, c_sel("UTF8String")) : "-"; }
static ob d_o(ob o, const char *s) { return ((ob (*)(ob, ob))c_msg)(o, c_sel(s)); }
static int d_ma(ob o, const char *s) { return ((signed char (*)(ob, ob, ob))c_msg)(o, c_sel("respondsToSelector:"), c_sel(s)); }
static void d_warstwa(ob l, int g)
{
	if (d_n++ > 3000 || g > 60) return;
	static const char *(*nazwa)(ob); if (!nazwa) *(void **)&nazwa = dlsym((void *)-2, "object_getClassName");
	prost r = ((prost (*)(ob, ob))c_msg)(l, s_bounds); char b[1200]; int n = 0;
#define DP(...) do { if (n < (int)sizeof(b) - 8) { n += snprintf(b + n, sizeof(b) - (ul)n, __VA_ARGS__); if (n > (int)sizeof(b) - 2) n = (int)sizeof(b) - 2; } } while (0)
	DP("%*s%s %.0fx%.0f%s a=%.2f", g, "", nazwa(l), r.w, r.h, ((signed char (*)(ob, ob))c_msg)(l, c_sel("isHidden")) ? " UKRYTA" : "", (double)((float (*)(ob, ob))c_msg)(l, c_sel("opacity")));
	ob del = d_o(l, "delegate"); if (del) DP(" <%s>", nazwa(del));
	if (d_ma(l, "groupName") && d_ma(l, "scale")) DP(" TLO skala=%.3f grupa=%s", ((double (*)(ob, ob))c_msg)(l, c_sel("scale")), d_nap(d_o(l, "groupName")));
	static const char *z[] = { "filters", "backgroundFilters", "compositingFilter", "effect" };
	for (int i = 0; i < 4; i++) { if (!d_ma(l, z[i])) continue; ob f = d_o(l, z[i]); if (f) { char t[420]; snprintf(t, sizeof(t), "%s", d_nap(d_o(f, "description"))); for (char *q = t; *q; q++) if (*q == '\n') *q = ' '; DP(" %s=%s", z[i], t); } }
	b[n++] = '\n'; write(d_f, b, (ul)n);
	ob s = d_o(l, "sublayers"); ul ile = s ? ((ul (*)(ob, ob))c_msg)(s, c_sel("count")) : 0;
	for (ul i = 0; i < ile; i++) d_warstwa(((ob (*)(ob, ob, ul))c_msg)(s, c_sel("objectAtIndex:"), i), g + 1);
}
static void d_zapisz(void *vc)
{
	ob w = d_o(d_o(vc, "view"), "window"); d_n = 0;
	if (w && (d_f = open("/private/var/local/drzewo.txt", 0x601, 0666)) >= 0) { d_warstwa(d_o(w, "layer"), 0); close(d_f); }
	c_rel(vc);
}
static void drzewo(ob vc) { if (!unlink("/private/var/local/drzewo-start")) c_po(c_czas(0, 1600000000ll), c_gl, c_ret(vc), d_zapisz); }
