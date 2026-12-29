/* Lżejsze szkło w Centrum sterowania (tylko okno SBControlCenterWindow). Domyślnie "fh": każdy kafelek zamiast szkła z własnym pobraniem tła ma jednolite,
 * półprzezroczyste tło i cienką ramkę; rozmycie pod spodem zostaje. Plik /private/var/local/lekkie-szklo zmienia litery przy następnym otwarciu ("-" = pełne szkło):
 * f: jednolite tło kafelków, h: bez połysku krawędzi, s: szkło w 1/4 rozdzielczości, o: bez warstwy kształtu, g: bez szkła i bez tła,
 * m: bez teł 67x67 (ucina części ikon), b: bez rozmycia pod spodem. */
extern char *strstr(const char *, const char *);
static char l_op[16] = "fh"; static int l_n[6];
static int l_ma(char c) { for (int i = 0; i < 15 && l_op[i]; i++) if (l_op[i] == c) return 1; return 0; }
static void l_ukryj(ob l, char c) { ((void (*)(ob, ob, int))c_msg)(l, s_hid, l_ma(c)); }
static void l_skala(ob l) { static int byl; if (l_ma('s')) byl = 1; if (byl) ((void (*)(ob, ob, double))c_msg)(l, c_sel("setScale:"), l_ma('s') ? .25 : .5); }
static void l_tlo(ob n, int wl)
{
	static ob kol, ram; static ob (*szary)(double, double); if (!szary) { *(void **)&szary = dlsym((void *)-2, "CGColorCreateGenericGray"); if (!szary) return; }
	if (!n) return;
	if (!kol) { kol = szary(1, .17); ram = szary(1, .3); }
	prost r = ((prost (*)(ob, ob))c_msg)(n, s_bounds); double m = r.w < r.h ? r.w : r.h;
	((void (*)(ob, ob, ob))c_msg)(n, c_sel("setBackgroundColor:"), wl ? kol : 0);
	((void (*)(ob, ob, double))c_msg)(n, c_sel("setCornerRadius:"), wl ? (m < 70 ? m / 2 : 34) : 0);
	((void (*)(ob, ob, ob))c_msg)(n, c_sel("setBorderColor:"), wl && l_ma('h') ? ram : 0);
	((void (*)(ob, ob, double))c_msg)(n, c_sel("setBorderWidth:"), wl && l_ma('h') ? .67 : 0);
}
static const char *l_nazwa(ob o) { static const char *(*f)(ob); if (!f) *(void **)&f = dlsym((void *)-2, "object_getClassName"); return f(o); }
static void l_jedna(ob l)
{
	const char *k = l_nazwa(l);
	if (!strcmp(k, "CABackdropLayer")) {
		ob del = d_o(l, "delegate");
		if (!del) { l_n[1]++; l_ukryj(l, 'm'); }
		else if (strstr(l_nazwa(del), "UISDFBackdropView")) { l_n[0]++; ((void (*)(ob, ob, int))c_msg)(l, s_hid, l_ma('g') || l_ma('f')); l_tlo(d_o(l, "superlayer"), l_ma('f')); l_skala(l); }
	} else if (!strcmp(k, "CASDFLayer")) {
		ob e = d_o(l, "effect"); const char *n = e ? l_nazwa(e) : "";
		if (strstr(n, "Highlight")) { l_n[2]++; l_ukryj(l, 'h'); } else if (strstr(n, "Output")) { l_n[3]++; l_ukryj(l, 'o'); }
	} else if (!strcmp(k, "MTMaterialLayer") && ((prost (*)(ob, ob))c_msg)(l, s_bounds).h >= 700) { l_n[4]++; l_ukryj(l, 'b'); }
}
static void l_idz(ob l, int g)
{
	if (g > 60) return;
	l_jedna(l); ob s = d_o(l, "sublayers"); ul ile = s ? ((ul (*)(ob, ob))c_msg)(s, c_sel("count")) : 0;
	for (ul i = 0; i < ile; i++) l_idz(((ob (*)(ob, ob, ul))c_msg)(s, c_sel("objectAtIndex:"), i), g + 1);
}
/* nowe kafelki (inna strona, rozwinięty moduł): od razu przy układaniu */
static void l_widok(ob v) { ob w = d_o(v, "window"); if (w && !strcmp(l_nazwa(w), "SBControlCenterWindow")) l_jedna(d_o(v, "layer")); }
static void (*o_ukl1)(ob, ob), (*o_ukl2)(ob, ob);
static void n_ukl1(ob v, ob c) { o_ukl1(v, c); l_widok(v); }
static void n_ukl2(ob v, ob c) { o_ukl2(v, c); l_widok(v); }
static void l_teraz(void *vc)
{
	ob w = d_o(d_o(vc, "view"), "window"); for (int i = 0; i < 6; i++) l_n[i] = 0;
	if (w) l_idz(d_o(w, "layer"), 0);
	char b[120]; snprintf(b, sizeof(b), "lekkie '%s': szklo %d, male %d, polysk %d, ksztalt %d, tlo %d", l_op, l_n[0], l_n[1], l_n[2], l_n[3], l_n[4]); c_log(b); c_rel(vc);
}
static void lekkie(ob vc)
{
	extern long read(int, void *, ul); int f = open("/private/var/local/lekkie-szklo", 0);
	for (int i = 0; i < 16; i++) l_op[i] = f < 0 && i < 2 ? "fh"[i] : 0;
	if (f >= 0) { long n = read(f, l_op, 15); close(f); for (long i = 0; i < n; i++) if (l_op[i] == '\n') l_op[i] = 0; }
	for (int i = 0; i < 3; i++) c_po(c_czas(0, (long long[]){ 1000000, 250000000, 700000000 }[i]), c_gl, c_ret(vc), l_teraz);
}
