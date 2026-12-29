/*
 * Spotlight: przy każdym kroku przewijania -[SearchUICollectionViewController scrollViewDidScroll:] woła selectAll: na polu wyszukiwania,
 * a zmiana zaznaczenia układa od nowa całą klawiaturę (ok. połowa pracy głównego wątku podczas przeciągania). Przy pustym polu nie ma czego zaznaczać, więc pomijamy.
 * Wyłącznik działający od razu: plik /private/var/local/bez-szukaj.
 */
static unsigned sz_ile;
static void (*o_zazn)(ob, ob, ob);
static void n_zazn(ob p, ob c, ob nad)
{
	ob t = ((ob (*)(ob, ob))c_msg)(p, c_sel("text")); ul n = t ? ((ul (*)(ob, ob))c_msg)(t, c_sel("length")) : 0;
	if (n || !access("/private/var/local/bez-szukaj", 0)) { o_zazn(p, c, nad); return; }
	if (!(sz_ile++ % 500)) c_log("szukaj: pominiete zaznaczenie pustego pola");
}
