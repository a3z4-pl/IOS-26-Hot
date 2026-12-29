/*
 * Złapanie strony ekranu początkowego palcem, gdy jeszcze jedzie: SpringBoard chował wtedy stronę z widżetami i zaraz ją pokazywał, dwa razy pod
 * rząd, tworząc widżety od nowa (7 widżetów = ok. 570 ms głównego wątku; dotyk przychodził potem w jednej paczce i ruch przepadał). Po ruchu
 * i tak wszystkie strony obok są widoczne (strony.h), więc dopóki trwa przewijanie, nie chowamy żadnej. Wyłącznik od razu: /private/var/local/bez-zlap
 * Stanu 3 (na czas jazdy) nie wolno pomijać: strona z widżetami wjeżdżała wtedy pusta.
 * Po zniknięciu strony każdy stos widżetów od razu zamieniał żywy widżet na zapisany obrazek (rozpakowanie na głównym wątku, razem ok. 100-150 ms,
 * akurat gdy palec łapie następną stronę). Robimy to po ok. sekundzie bez przewijania, po jednym stosie. Wyłącznik: /private/var/local/bez-zlap4
 */
static int zl_jazda; static void (*o_zlj)(ob, ob, signed char), (*o_zlw)(ob, ob, long), (*o_zlc)(ob, ob); static ob (*zl_kl)(ob);
static u64 zl_kiedy; static int zl_znika, zl_nr; static void (*o_zlu)(ob, ob, long), (*o_zld)(ob, ob, signed char);
extern unsigned long long clock_gettime_nsec_np(int);
static u64 zl_ms(void) { return clock_gettime_nsec_np(4) / 1000000; }
static int zl_stan(ob w) { return ((int (*)(ob, ob))c_msg)(w, c_sel("_appearState")); }	/* 0 = niewidoczny */
static void zl_potem(void *w)
{
	if (zl_stan(w) == 0) { if (zl_jazda || zl_ms() - zl_kiedy < 700) { c_po(c_czas(0, 500000000ll), c_gl, w, zl_potem); return; } o_zlu(w, c_sel("_layoutWithAnimationUpdateMode:"), 0); }
	c_rel(w);
}
static void n_zlu(ob w, ob c, long tryb)
{
	if (zl_znika && c_watek() && zl_stan(w) == 0 && access("/private/var/local/bez-zlap4", 0)) { c_po(c_czas(0, 900000000ll + (zl_nr++ % 8) * 60000000ll), c_gl, c_ret(w), zl_potem); return; }
	o_zlu(w, c, tryb);
}
static void n_zld(ob w, ob c, signed char a) { int g = c_watek(); if (g) zl_znika++; o_zld(w, c, a); if (g) zl_znika--; }
static int zl_nie(ob w) { return zl_jazda && c_watek() && zl_kl(w) == c_kl("SBIconListView") && access("/private/var/local/bez-zlap", 0); }
static void n_zlj(ob w, ob c, signed char a) { zl_kiedy = zl_ms(); if (a) zl_jazda = 1; o_zlj(w, c, a); if (!a) zl_jazda = 0; }
static void n_zlw(ob w, ob c, long v) { if (v == 2 && zl_nie(w)) return; o_zlw(w, c, v); }
static void n_zlc(ob w, ob c) { if (!zl_nie(w)) o_zlc(w, c); }
static void zlap(void)
{
	*(void **)&zl_kl = dlsym((void *)-2, "object_getClass"); if (!zl_kl) return;
	podepnij("SBRootFolderView", "_updateScrollingState:", (ob)n_zlj, &o_zlj); podepnij("SBIconListView", "setContentVisibility:", (ob)n_zlw, &o_zlw); podepnij("SBIconListView", "hideAllIcons", (ob)n_zlc, &o_zlc);
	podepnij("SBHWidgetStackViewController", "_layoutWithAnimationUpdateMode:", (ob)n_zlu, &o_zlu); podepnij("SBHWidgetStackViewController", "viewDidDisappear:", (ob)n_zld, &o_zld);
}
