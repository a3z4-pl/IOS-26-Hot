/*
 * SpringBoard: pasek głośności przy prawej krawędzi, bo Mi 9 ma tam przyciski (iPhone po lewej).
 * -[SBElasticValueViewController centerForState:sliderSize:bounds:] liczy środek paska od lewej; w pionie (oś 2) odbijamy x. Wyłącznik: plik /private/var/local/glosnosc-lewa.
 */
typedef struct { double x, y; } punkt; typedef struct { double w, h; } rozm;
static punkt (*o_srodek)(ob, ob, long, rozm, prost);
static punkt n_srodek(ob s, ob c, long stan, rozm r, prost b)
{
	punkt p = o_srodek(s, c, stan, r, b); static int raz;
	long os = ((long (*)(ob, ob))c_msg)(s, c_sel("axis"));
	if (raz < 4) { char t[160]; raz++; snprintf(t, sizeof(t), "glosnosc: stan %ld os %ld srodek %d,%d pasek %dx%d ekran %dx%d", stan, os, (int)p.x, (int)p.y, (int)r.w, (int)r.h, (int)b.w, (int)b.h); c_log(t); }
	if (os == 2 && access("/private/var/local/glosnosc-lewa", 0)) p.x = b.x * 2 + b.w - p.x;
	return p;
}
