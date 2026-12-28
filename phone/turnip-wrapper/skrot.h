/* Skrót zawartości obrazka. */
typedef unsigned long long u64;
static inline u64 mum(u64 a, u64 b) { __uint128_t r = (__uint128_t)a * b; return (u64)r ^ (u64)(r >> 64); }
typedef u64 __attribute__((aligned(1), may_alias)) u64n;
#define S0 0xa0761d6478bd642full
#define S1 0xe7037ed1a0b428dbull
typedef struct { u64 a, b, c, d; } stan;
static inline void linia64(stan *s, const unsigned char *p)
{ const u64n *q = (const u64n *)p; s->a = mum(q[0] ^ S0, q[1] ^ s->a); s->b = mum(q[2] ^ S1, q[3] ^ s->b); s->c = mum(q[4] ^ 0x8ebc6af09c88c6e3ull, q[5] ^ s->c); s->d = mum(q[6] ^ 0x589965cc75374cc3ull, q[7] ^ s->d); }
/* całość */
static u64 skrot(const unsigned char *p, unsigned long n)
{
	stan s = { S0, S1, 1, 2 }; u64 h = n; const unsigned char *k = p + n;
	for (; p + 64 <= k; p += 64) { __builtin_prefetch(p + 1024); linia64(&s, p); }
	for (; p + 8 <= k; p += 8) h = mum(*(const u64n *)p ^ S0, h ^ S1);
	for (; p < k; p++) h = mum(*p ^ S0, h ^ S1);
	return mum(s.a ^ s.b ^ h, s.c ^ s.d ^ 0x1d8e4e27c47d124full) | 1;
}
/*
 * Duży obraz po ćwiartce: co czwarta 64-bajtowa porcja wiersza, w każdym wierszu przesunięta o jedną, faza 0..3. Cztery fazy razem
 * obejmują każdy bajt, więc każda zmiana wychodzi najpóźniej w czwartym sprawdzeniu, a zmiana na 4 wiersze lub 256 bajtów od razu.
 */
static u64 skrot4(const unsigned char *p, unsigned long wiersz, unsigned h, unsigned szer, unsigned faza)
{
	stan s = { S0, S1, 1, 2 }; u64 r = faza + 1;
	for (unsigned y = 0; y < h; y++, p += wiersz) {
		unsigned long x = ((y + faza) & 3) * 64;
		for (; x + 64 <= szer; x += 256) { __builtin_prefetch(p + x + 1024); linia64(&s, p + x); }
		if (x < szer) for (; x < szer; x++) r = mum(p[x] ^ S0, r ^ S1);
	}
	return mum(s.a ^ s.b ^ r, s.c ^ s.d ^ 0x1d8e4e27c47d124full) | 1;
}
