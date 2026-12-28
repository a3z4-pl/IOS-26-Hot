#include <stdio.h>
#include <stdlib.h>
#include "popraw.h"
int main(int c, char **v) { FILE *f = fopen(v[1], "rb"); static unsigned w[1 << 18], def[1 << 18]; unsigned long n = fread(w, 4, 1 << 18, f); struct popraw_wynik r;
	int k = popraw_spirv(w, n, def, 1 << 18, &r); printf("%d %u %u %u\n", k, r.zaokr, r.konw, r.denorm); f = fopen(v[2], "wb"); fwrite(w, 4, n, f); fclose(f); return 0; }
