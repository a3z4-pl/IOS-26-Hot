/* profil.h z nakładki w programie testowym: plik /private/var/local/profil-probaca włącza czekający wątek */
typedef unsigned long ul; typedef unsigned long long u64;
extern long write(int, const void *, ul); extern ul strlen(const char *); extern const char *getprogname(void);
extern int access(const char *, int), open(const char *, int, ...), close(int), snprintf(char *, ul, const char *, ...), strcmp(const char *, const char *);
#include "../../szybkie-shadery/profil.h"
