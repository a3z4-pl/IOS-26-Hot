/*
 * SpringBoard: latarka. AVFlashlight pyta usługę aparatu, której tu nie ma, więc podmieniamy jego metody: poziom trafia do kolejki
 * /private/var/local/latarka.fifo, a diodami steruje usługa pl.mi9.latarka (cepheus/phone/tools/cepheus-latarka.c). Gdy usługa sama
 * zgasi diody (ciepło, czas), zostawia plik latarka.zgas, a my odznaczamy przycisk. Wyłącznik: /private/var/local/bez-latarki + restart interfejsu.
 * AVFlashlightInternal: poziom (float) pod +28, dostępna +24, przegrzana +25. Oryginalny init bez
 * usługi aparatu oddaje zero, więc jest własny; obiekt żyje do końca procesu (dealloc sprzątałby zamek, którego nie tworzymy).
 */
#define LA_P "/private/var/local/"
static ob la_klucz, la_ob; static unsigned la_nr;
static void la_wyslij(int v) { char b[16]; int n = snprintf(b, sizeof(b), "%d\n", v), f = open(LA_P "latarka.fifo", 5 /* O_WRONLY | O_NONBLOCK */); if (f < 0) { c_log("latarka: brak uslugi"); return; } write(f, b, (ul)n); close(f); }
static float *la_poziom(ob s) { char *w = *(char **)((char *)s + 8); return w ? (float *)(w + 28) : 0; }
static void la_stan(ob s, float v)
{
	float *p = la_poziom(s); if (!p || *p == v) return;
	((void (*)(ob, ob, ob))c_msg)(s, c_sel("willChangeValueForKey:"), la_klucz); *p = v; ((void (*)(ob, ob, ob))c_msg)(s, c_sel("didChangeValueForKey:"), la_klucz);
}
static void la_pilnuj(void *nr)
{
	if ((ul)nr != la_nr || !la_ob) return;
	if (!access(LA_P "latarka.zgas", 0)) { c_log("latarka: usluga zgasila"); la_stan(la_ob, 0); return; }
	c_po(c_czas(0, 1000000000ll), c_gl, nr, la_pilnuj);
}
static signed char la_ustaw(ob s, ob c, float v, ob *blad)
{
	(void)c; if (blad) *blad = 0; if (!(v >= 0)) v = 0; if (v > 1) v = 1;	/* „największy dostępny” to FLT_MAX */
	la_wyslij((int)(v * 1000 + .5f)); la_stan(s, v); la_nr++; la_ob = 0;
	if (v > 0) { la_ob = c_ret(s); c_po(c_czas(0, 2000000000ll), c_gl, (void *)(ul)la_nr, la_pilnuj); }
	return 1;
}
static void la_zgas(ob s, ob c) { la_ustaw(s, c, 0, 0); }
static signed char la_wlacz(ob s, ob c, ob *blad) { (void)s; (void)c; if (blad) *blad = 0; return 1; }
static signed char la_tak(ob s, ob c) { (void)s; (void)c; return 1; }
static signed char la_nie(ob s, ob c) { (void)s; (void)c; return 0; }
static float la_ile(ob s, ob c) { (void)c; float *p = la_poziom(s); return p ? *p : 0; }
static void la_nic(ob s, ob c) { (void)s; (void)c; }
/* Kontroler SpringBoarda (latarka pod +8, dostępna pod +105) powstaje przed naszą biblioteką i zapamiętuje „nie ma latarki”: dokładamy mu ją. */
static void la_podlacz(void *x)
{
	(void)x; ob k = c_kl("SBUIFlashlightController"), kl = c_kl("AVFlashlight"); if (!k || !kl) { c_log("latarka: brak kontrolera"); return; }
	char *s = ((ob (*)(ob, ob))c_msg)(k, c_sel("sharedInstance")); if (!s) { c_log("latarka: kontroler pusty"); return; }
	ob *la = (ob *)(s + 8); char b[96]; snprintf(b, sizeof(b), "latarka: kontroler ma diode %d, dostepna %d", *la != 0, s[105]); c_log(b);
	if (*la) return;
	ob f = ((ob (*)(ob, ob))c_msg)(((ob (*)(ob, ob))c_msg)(kl, c_sel("alloc")), c_sel("init")); if (!f) { c_log("latarka: init zwrocil zero"); return; }
	*la = f; ((void (*)(ob, ob, ob, ob, ul, void *))c_msg)(f, c_sel("addObserver:forKeyPath:options:context:"), s, la_klucz, 1, 0);
	((void (*)(ob, ob, int, int))c_msg)(s, c_sel("_updateObservedAvailability:isOverheated:"), 1, 0);
	snprintf(b, sizeof(b), "latarka: dolozona, dostepna %d", s[105]); c_log(b);
}
static ob la_init(ob s, ob c)
{
	(void)c; ob k = c_kl("AVFlashlightInternal"); if (!k) return 0;
	char *w = ((ob (*)(ob, ob))c_msg)(((ob (*)(ob, ob))c_msg)(k, c_sel("alloc")), c_sel("init")); if (!w) return 0;
	w[24] = 1; *(ob *)((char *)s + 8) = w; c_ret(s); return s;
}
static float la_zero(ob s, ob c) { (void)s; (void)c; return 0; }
static void la_nicf(ob s, ob c, float v) { (void)s; (void)c; (void)v; }
static void latarka(void)
{
	if (!access(LA_P "bez-latarki", 0)) return;
	ob k = c_kl("AVFlashlight"); if (!k) { dlopen("/System/Library/PrivateFrameworks/AVFCapture.framework/AVFCapture", 2); k = c_kl("AVFlashlight"); }
	ob (*meta)(ob) = (ob (*)(ob))dlsym((void *)-2, "object_getClass"), (*napis)(ob, const char *, unsigned) = (ob (*)(ob, const char *, unsigned))dlsym((void *)-2, "CFStringCreateWithCString");
	if (!k || !meta || !napis) { c_log("latarka: brak klasy"); return; }
	la_klucz = napis(0, "flashlightLevel", 0x08000100);
	const struct { ob k; const char *m; ob f; } z[] = { { meta(k), "hasFlashlight", (ob)la_tak }, { k, "init", (ob)la_init }, { k, "beamWidth", (ob)la_zero }, { k, "setBeamWidth:", (ob)la_nicf }, { k, "_setupFlashlight", (ob)la_nic }, { k, "_teardownFlashlight", (ob)la_nic }, { k, "_reconnectToServer", (ob)la_nic },
		{ k, "isAvailable", (ob)la_tak }, { k, "isOverheated", (ob)la_nie }, { k, "beamWidthControlSupported", (ob)la_nie }, { k, "setFlashlightLevel:withError:", (ob)la_ustaw },
		{ k, "flashlightLevel", (ob)la_ile }, { k, "turnPowerOnWithError:", (ob)la_wlacz }, { k, "turnPowerOff", (ob)la_zgas } };
	unsigned n = 0; for (unsigned i = 0; i < sizeof(z) / sizeof(z[0]); i++) { ob t = c_met(z[i].k, c_sel(z[i].m)); if (t) { c_ust(t, z[i].f); n++; } }
	c_po(c_czas(0, 4000000000ll), c_gl, 0, la_podlacz); la_wyslij(0); char b[48]; snprintf(b, sizeof(b), "latarka: metod %u z 14", n); c_log(b);
}
