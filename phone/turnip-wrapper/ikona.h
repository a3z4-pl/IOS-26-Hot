/*
 * SpringBoard: ikona Aparatu. Aplikacja ma etykietę „still-camera”, a MobileGestalt odpowiada, że telefon nie ma aparatu (nie ma sterownika
 * Apple), więc iOS ją ukrywa. Zdejmujemy tę etykietę; bez etykiet aplikacja jest widoczna. Wyłącznik: /private/var/local/bez-ikony-aparatu
 */
static ob (*ik_stare)(ob, ob); static ob ik_etyk; static int ik_mowil;
static ob ik_tagi(ob s, ob c)
{
	ob t = ik_stare(s, c);
	if (t && ((signed char (*)(ob, ob, ob))c_msg)(t, c_sel("containsObject:"), ik_etyk)) { if (!ik_mowil++) c_log("ikona aparatu: etykieta zdjeta"); return 0; }
	return t;
}
static void ikona(void)
{
	if (!access("/private/var/local/bez-ikony-aparatu", 0)) return;
	ob k = c_kl("SBApplicationInfo"), m = k ? c_met(k, c_sel("tags")) : 0; ob (*napis)(ob, const char *, unsigned) = (ob (*)(ob, const char *, unsigned))dlsym((void *)-2, "CFStringCreateWithCString");
	if (!m || !napis) { c_log("ikona aparatu: brak metody"); return; }
	ik_etyk = napis(0, "still-camera", 0x08000100); ik_stare = (ob (*)(ob, ob))c_ust(m, (ob)ik_tagi); c_log("ikona aparatu: podmieniona");
}
