/*
 * Karty menedżera aplikacji: próby, ile kosztują ich części. Plik /private/var/local/karty z literami, działa przy następnym ułożeniu kart:
 * c = bez cienia, t = bez rozmytej tapety na wierzchu karty, z = bez zrzutu aplikacji, n = zrzut zmniejszany bez wygładzania, l = zwykłym filtrem liniowym.
 */
static int k_ma(char c)
{
	char b[16]; int f = open("/private/var/local/karty", 0); if (f < 0) return 0;
	long n = read(f, b, sizeof(b)); close(f); for (long i = 0; i < n; i++) if (b[i] == c) return 1;
	return 0;
}
static void (*o_cien)(ob, ob), (*o_kar)(ob, ob);
static void k_szukaj(ob w, ob kl, int g, int m)
{
	ob s = ((ob (*)(ob, ob))c_msg)(w, c_sel("subviews")); ul n = s ? ((ul (*)(ob, ob))c_msg)(s, c_sel("count")) : 0;
	for (ul i = 0; i < n; i++) {
		ob d = ((ob (*)(ob, ob, ul))c_msg)(s, c_sel("objectAtIndex:"), i);
		if (((signed char (*)(ob, ob, ob))c_msg)(d, c_sel("isKindOfClass:"), kl)) ((void (*)(ob, ob, int))c_msg)(d, s_hid, m); else if (g < 2) k_szukaj(d, kl, g + 1, m);
	}
}
static void k_filtr(ob l, int g)	/* warstwa obrazka zrzutu: zapisz filtr do dziennika, podmień na próbę */
{
	ob t = ((ob (*)(ob, ob))c_msg)(l, c_sel("contents")); static int ile;
	if (t) {
		if (ile++ < 6) { prost r = ((prost (*)(ob, ob))c_msg)(l, s_bounds); char b[200]; snprintf(b, sizeof(b), "zrzut %.0fx%.0f filtr %s", r.w, r.h, d_nap(d_o(l, "minificationFilter"))); c_log(b); }
		const char *f = k_ma('n') ? "nearest" : k_ma('l') ? "linear" : 0;
		if (f) ((void (*)(ob, ob, ob))c_msg)(l, c_sel("setMinificationFilter:"), ((ob (*)(ob, ob, const char *))c_msg)(c_kl("NSString"), c_sel("stringWithUTF8String:"), f));
	}
	ob s = d_o(l, "sublayers"); ul n = s ? ((ul (*)(ob, ob))c_msg)(s, c_sel("count")) : 0;
	for (ul i = 0; i < n && g < 8; i++) k_filtr(((ob (*)(ob, ob, ul))c_msg)(s, c_sel("objectAtIndex:"), i), g + 1);
}
static void (*o_zrz)(ob, ob); static void n_zrz(ob w, ob c) { o_zrz(w, c); k_filtr(d_o(w, "layer"), 0); }
static void n_cien(ob w, ob c) { o_cien(w, c); static int byl; int m = k_ma('c'); if (m) byl = 1; if (byl) k_szukaj(w, c_kl("UIView"), 0, m); }	/* dzieci cienia: sam widok iOS odkrywa z powrotem */
static void n_kar(ob w, ob c)
{
	o_kar(w, c); static int byl; int m = k_ma('t'); if (m) byl = 1; ob k = c_kl("SBWallpaperEffectView"); if (byl && k) k_szukaj(w, k, 0, m);
	static int bz; m = k_ma('z'); if (m) bz = 1; k = c_kl("SBAppSwitcherReusableSnapshotView"); if (bz && k) k_szukaj(w, k, 0, m);
}
static void karty(void)
{
	podepnij("SBAppSwitcherPageShadowView", "layoutSubviews", (ob)n_cien, &o_cien);
	podepnij("SBSwitcherSnapshotImageView", "layoutSubviews", (ob)n_zrz, &o_zrz);
	podepnij("SBAppSwitcherPageView", "layoutSubviews", (ob)n_kar, &o_kar);
}
