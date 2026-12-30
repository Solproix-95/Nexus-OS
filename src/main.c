// Un solo programma per tutto (la memoria e' condivisa): "nexus" e' il desktop, "nexus esplora", "nexus blocco"... i programmi.
#define _GNU_SOURCE
#include "nx.h"
#include <grp.h>
#include <unistd.h>
int guscio(void); int esplora(const char *); int blocco(const char *); int impostazioni(const char *); int attivita(const char *); int componenti(void); int virtuale(void); int tasti(void); int cursori(const char *); int finestra_negozio(void);
int main(int n, char **v) {
  if (n > 2 && !strcmp(v[1], "cursori")) return cursori(v[2]);
  if (n > 1 && !strcmp(v[1], "componenti")) return componenti(); if (n > 1 && !strcmp(v[1], "virtuale")) return virtuale(); if (n > 1 && !strcmp(v[1], "tasti")) return tasti();   // senza grafica: lo lancia il servizio di sistema
  // Il desktop non gira mai come amministratore: se lo avvia il sistema, qui diventa "utente" (1000) e non puo' piu' tornare indietro.
  if (getuid() == 0 && access("/run/nexus", F_OK) == 0 && !getenv("NEXUS_PROVA")) { gid_t g[4]; int n_ = 0; static const char *const G[] = {"audio", "video", "render"}; for (int i = 0; i < 3; i++) { struct group *q = getgrnam(G[i]); if (q) g[n_++] = q->gr_gid; }   // solo per usare suono e grafica
    if (setgroups(n_, g) || setgid(1000) || setuid(1000) || setuid(0) == 0) return 1; }
  const char *p = n > 1 ? v[1] : "guscio", *a = n > 2 ? v[2] : NULL; if (!nx_apri()) return 1;
  if (!strcmp(p, "esplora")) return esplora(a); if (!strcmp(p, "negozio")) return finestra_negozio(); if (!strcmp(p, "blocco")) return blocco(a); if (!strcmp(p, "impostazioni")) return impostazioni(a); if (!strcmp(p, "attivita")) return attivita(a); return guscio();
}
