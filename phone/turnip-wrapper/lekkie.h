/* Lżejsze szkło w Centrum sterowania (tylko okno SBControlCenterWindow). Domyślnie "fh": każdy kafelek zamiast szkła z własnym pobraniem tła ma jednolite,
 * półprzezroczyste tło i cienką ramkę; rozmycie pod spodem zostaje. Plik /private/var/local/lekkie-szklo zmienia litery przy następnym otwarciu ("-" = pełne szkło):
 * f: jednolite tło kafelków, h: bez połysku krawędzi, s: szkło w 1/4 rozdzielczości, o: bez warstwy kształtu, g: bez szkła i bez tła,
 * m: bez teł 67x67 (ucina części ikon), b: bez rozmycia pod spodem. */
extern char *strstr(const char *, const char *);
static char l_op[16] = "fh"; static int l_n[6];
static int l_ma(char c) { for (int i = 0; i < 15 && l_op[i]; i++) if (l_op[i] == c) return 1; return 0; }
static void l_ukryj(ob l, char c) { ((void (*)(ob, ob, int))c_msg)(l, s_hid, l_ma(c)); }
static void l_skala(ob l) { static int byl; if (l_ma('s')) byl = 1; if (byl) ((void (*)(ob, ob, double))c_msg)(l, c_sel("setScale:"), l_ma('s') ? .25 : .5); }
/* Tło kafelka to osobna warstwa pod szkłem: zaokrąglenie ustawione na warstwie widoku iOS kasuje przy późniejszym odświeżeniu (kwadratowe kafelki) */
static void l_tlo(ob l, int wl)
{
	static ob kol, ram; static char klucz; static ob (*szary)(double, double), (*daj)(ob, const void *); static void (*przyp)(ob, const void *, ob, ul);
	if (!szary) { *(void **)&daj = dlsym((void *)-2, "objc_getAssociatedObject"); *(void **)&przyp = dlsym((void *)-2, "objc_setAssociatedObject"); *(void **)&szary = dlsym((void *)-2, "CGColorCreateGenericGray"); if (!szary || !daj || !przyp) { szary = 0; return; } }
	if (!kol) { kol = szary(1, .17); ram = szary(1, .3); }
	ob n = d_o(l, "superlayer"), t = daj(l, &klucz); if (!n || (!t && !wl)) return;
	prost r = ((prost (*)(ob, ob))c_msg)(l, s_frame_g); double m = r.w < r.h ? r.w : r.h; if (m < 1) return;
	ob tr = c_kl("CATransaction"); int nowa = !t; if (nowa) {
		d_o(tr, "begin"); ((void (*)(ob, ob, int))c_msg)(tr, c_sel("setDisableActions:"), 1);
		t = d_o(c_kl("CALayer"), "new"); przyp(l, &klucz, t, 1); c_rel(t);
		((void (*)(ob, ob, ob))c_msg)(t, c_sel("setBackgroundColor:"), kol); ((void (*)(ob, ob, ob))c_msg)(t, c_sel("setBorderColor:"), ram);
	}
	if (d_o(t, "superlayer") != n) ((void (*)(ob, ob, ob, unsigned))c_msg)(n, c_sel("insertSublayer:atIndex:"), t, 0);
	((void (*)(ob, ob, int))c_msg)(t, s_hid, !wl); ((void (*)(ob, ob, prost))c_msg)(t, s_frame, r);
	((void (*)(ob, ob, double))c_msg)(t, c_sel("setCornerRadius:"), m < 70 ? m / 2 : 34); ((void (*)(ob, ob, double))c_msg)(t, c_sel("setBorderWidth:"), l_ma('h') ? .67 : 0);
	if (nowa) d_o(tr, "commit");
}
static const char *l_nazwa(ob o) { static const char *(*f)(ob); if (!f) *(void **)&f = dlsym((void *)-2, "object_getClassName"); return f(o); }
static void l_jedna(ob l)
{
	const char *k = l_nazwa(l);
	if (!strcmp(k, "CABackdropLayer")) {
		ob del = d_o(l, "delegate");
		if (!del) { l_n[1]++; l_ukryj(l, 'm'); }
		else if (strstr(l_nazwa(del), "UISDFBackdropView")) { l_n[0]++; ((void (*)(ob, ob, int))c_msg)(l, s_hid, l_ma('g') || l_ma('f')); l_tlo(l, l_ma('f')); l_skala(l); }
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
static void b_szklo(ob v);
static void l_widok(ob v)
{
	ob w = d_o(v, "window"); if (!w) return; const char *k = l_nazwa(w);
	if (!strcmp(k, "SBControlCenterWindow")) l_jedna(d_o(v, "layer")); else if (!strcmp(k, "SBHomeScreenWindow")) b_szklo(v);
}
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
/* Biblioteka aplikacji: szkła kategorii i pola wyszukiwania pobierają tło całego ekranu w każdej klatce. Zamiast nich kategoria i pole dostają
 * półprzezroczyste tło z cienką ramką. Wyłącznik: plik /private/var/local/pelna-biblioteka (czytany przy starcie interfejsu). */
static int b_wl(void) { static int s; if (!s) s = access("/private/var/local/pelna-biblioteka", 0) ? 1 : 2; return s == 1; }
static void b_szklo(ob v)
{
	if (!b_wl()) return;
	for (ob p = d_o(v, "superview"); p; p = d_o(p, "superview")) {
		const char *k = l_nazwa(p); if (!strcmp(k, "SBHLibraryPodFolderView") || !strcmp(k, "SBHSearchBar") || !strcmp(k, "SBFolderContainerView")) break;
		if (!strcmp(k, "SBRootFolderView") || !d_o(p, "superview")) return;
	}
	ob l = d_o(v, "layer"); ((void (*)(ob, ob, int))c_msg)(l, s_hid, 1);
}
static void b_tlo(ob v)
{
	static ob kol, ram; static char klucz; static ob (*szary)(double, double), (*daj)(ob, const void *); static void (*przyp)(ob, const void *, ob, ul);
	if (!b_wl()) return;
	if (!szary) { *(void **)&daj = dlsym((void *)-2, "objc_getAssociatedObject"); *(void **)&przyp = dlsym((void *)-2, "objc_setAssociatedObject"); *(void **)&szary = dlsym((void *)-2, "CGColorCreateGenericGray"); if (!szary || !daj || !przyp) { szary = 0; return; } }
	if (!kol) { kol = szary(1, .2); ram = szary(1, .3); }
	ob n = d_o(v, "layer"), t = daj(v, &klucz), tr = c_kl("CATransaction"); prost r = ((prost (*)(ob, ob))c_msg)(n, s_bounds); double m = r.w < r.h ? r.w : r.h; if (m < 1) return;
	d_o(tr, "begin"); ((void (*)(ob, ob, int))c_msg)(tr, c_sel("setDisableActions:"), 1);
	if (!t) {
		t = d_o(c_kl("CALayer"), "new"); przyp(v, &klucz, t, 1); c_rel(t);
		((void (*)(ob, ob, ob))c_msg)(t, c_sel("setBackgroundColor:"), kol); ((void (*)(ob, ob, ob))c_msg)(t, c_sel("setBorderColor:"), ram); ((void (*)(ob, ob, double))c_msg)(t, c_sel("setBorderWidth:"), .67);
	}
	if (d_o(t, "superlayer") != n) ((void (*)(ob, ob, ob, unsigned))c_msg)(n, c_sel("insertSublayer:atIndex:"), t, 0);
	((void (*)(ob, ob, prost))c_msg)(t, s_frame, r); ((void (*)(ob, ob, double))c_msg)(t, c_sel("setCornerRadius:"), m < 70 ? m / 2 : 34);
	d_o(tr, "commit");
}
static void (*o_kat)(ob, ob), (*o_pole)(ob, ob);
static void n_kat(ob v, ob c) { o_kat(v, c); b_tlo(v); }
static void n_pole(ob v, ob c) { o_pole(v, c); b_tlo(v); }
