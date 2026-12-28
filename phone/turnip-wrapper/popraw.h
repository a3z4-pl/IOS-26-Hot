/*
 * Odchudzanie SPIR-V z metal2vulkan, w miejscu, bez zmiany długości:
 *  1. ręczne zaokrąglanie wyjścia do 8 bitów (OpSelect((stała_push >> n & 15) == 2, zaokrąglone, x)) -> zawsze x;
 *     zaokrągla i tak sprzęt przy zapisie do celu unorm.
 *  2. FConvert do half i zaraz z powrotem do float -> kopia wartości sprzed konwersji.
 *  3. ręczne zerowanie liczb zdenormalizowanych po każdym działaniu:
 *     OpSelect((u & 0x7f800000) == 0, u & 0x80000000, u) -> zawsze u; Adreno 6xx i tak zeruje je w fp32.
 * Martwe instrukcje usuwa potem kompilator Turnipa. Zwraca liczbę zmian, a gdy czegoś nie rozumie, 0 i nic nie rusza.
 */
struct popraw_wynik { unsigned zaokr, konw, denorm; };
/* czy id to stała v (skalar albo wektor z samych v) */
static int popraw_stala(const unsigned *w, const unsigned *def, unsigned bound, unsigned id, unsigned v)
{
	if (id >= bound || !def[id]) return 0;
	const unsigned *q = w + def[id];
	if ((q[0] & 0xffff) == 43) return (q[0] >> 16) == 4 && q[3] == v;
	if ((q[0] & 0xffff) == 46) return v == 0;
	if ((q[0] & 0xffff) != 44) return 0;
	for (unsigned k = 3; k < q[0] >> 16; k++) {
		if (q[k] >= bound || !def[q[k]] || (w[def[q[k]]] & 0xffff) != 43 || w[def[q[k]] + 3] != v) return 0;
	}
	return (q[0] >> 16) > 3;
}
static int popraw_spirv(unsigned *w, unsigned long n, unsigned *def, unsigned bound_max, struct popraw_wynik *r)
{
	r->zaokr = r->konw = r->denorm = 0;
	if (n < 5 || w[0] != 0x07230203u || w[3] > bound_max) return 0;
	unsigned bound = w[3];
	for (unsigned i = 0; i < bound; i++) def[i] = 0;
	/* def[id] = położenie instrukcji, która go tworzy */
	for (unsigned long p = 5; p < n;) {
		unsigned op = w[p] & 0xffff, l = w[p] >> 16, id = 0;
		if (!l || p + l > n) return 0;
		if (op >= 19 && op <= 39 && l >= 2) id = w[p + 1];			/* OpType* */
		else if (l >= 3 && ((op >= 41 && op <= 61) || (op >= 77 && op <= 98) || (op >= 100 && op <= 215) || op == 12)) id = w[p + 2];
		if (id) { if (id >= bound) return 0; def[id] = (unsigned)p; }
		p += l;
	}
#define OP(id) ((id) < bound && def[id] ? w[def[id]] & 0xffff : 0)
#define A(id, k) w[def[id] + (k)]
	for (unsigned long p = 5; p < n; p += w[p] >> 16) {
		unsigned op = w[p] & 0xffff, l = w[p] >> 16;
		if (op == 169 && l == 6) {						/* OpSelect T id war a b */
			unsigned c = w[p + 3], a = w[p + 4], u = w[p + 5];
#define ST(id, v) popraw_stala(w, def, bound, id, v)
			if (OP(c) == 170 && OP(a) == 199 && OP(A(c, 3)) == 199 && ST(A(c, 4), 0) && A(a, 3) == u && ST(A(a, 4), 0x80000000u) &&
			    A(A(c, 3), 3) == u && ST(A(A(c, 3), 4), 0x7f800000u)) { w[p + 4] = u; r->denorm++; continue; }
			if (OP(c) != 170 || OP(a) != 133) continue;			/* IEqual, FMul */
			unsigned x = A(c, 3), dwa = A(c, 4), k = A(a, 4);
			if (OP(x) != 199 || OP(dwa) != 43 || A(dwa, 3) != 2) continue;	/* BitwiseAnd, stała 2 */
			unsigned s = A(x, 3), m = A(x, 4);
			if (OP(m) != 43 || A(m, 3) != 15 || OP(s) != 194) continue;	/* & 15, ShiftRightLogical */
			if (OP(k) != 43 || A(k, 3) != 0x3b808081u) continue;		/* 1/255 */
			w[p + 4] = w[p + 5]; r->zaokr++;
		} else if (op == 115 && l == 4) {					/* OpFConvert T id v */
			unsigned h = w[p + 3];
			if (OP(h) != 115) continue;
			unsigned v = A(h, 3);
			if (v >= bound || !def[v] || A(v, 1) != w[p + 1]) continue;	/* ten sam typ przed i po */
			unsigned t = w[p + 1], sk = OP(t) == 23 ? A(t, 2) : t, ht = A(h, 1), hs = OP(ht) == 23 ? A(ht, 2) : ht;
			if (OP(sk) != 22 || A(sk, 2) != 32 || OP(hs) != 22 || A(hs, 2) != 16) continue;
			w[p] = 4u << 16 | 83; w[p + 3] = v; r->konw++;			/* OpCopyObject */
		}
	}
#undef OP
#undef ST
#undef A
	return (int)(r->zaokr + r->konw + r->denorm);
}
