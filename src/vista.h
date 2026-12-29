// vista: l'elenco dei file con le icone. E' uno solo, usato sia dalla scrivania sia da Esplora file.
#pragma once
#include "file.h"
#include "nx.h"
enum { SCRIVANIA, GRIGLIA, ELENCO };
typedef struct Vista {
  Fin *f; char dir[PATH_MAX]; Elem *v; int n, modo, ancora, fuoco; bool cestino, bianco; Scorri s; char filtro[128]; int guarda, segno; const char *errore;
  int rinomina; Campo nome; char da_rinominare[NAME_MAX + 1];       // il nome che si sta scrivendo sotto l'icona
  bool lazo; double lx, ly; bool griglia_nuova; int tira; bool tirando; double tx, ty; int sopra_a;   // tira: l'icona che si sta trascinando (-1 nessuna); sopra_a: la cartella su cui si trova
  bool lavora; Rett zona; int *mostra, n_mostra;
  void (*entra)(struct Vista *, const char *dir);                    // aprire una cartella (Esplora ci entra, la scrivania apre Esplora)
} Vista;
void vista_nuova(Vista *w, Fin *f, int modo, void (*entra)(Vista *, const char *));
void vista_cartella(Vista *w, const char *dir);
void vista_rileggi(Vista *w);
void vista_giro(Vista *w, Rett zona);        // disegna e risponde a mouse e tasti
void vista_filtra(Vista *w, const char *filtro);
int vista_scelti(Vista *w, long long *peso);
enum { V_NUOVA_CARTELLA = 1, V_NUOVO_TESTO, V_APRI, V_TAGLIA, V_COPIA, V_INCOLLA, V_RINOMINA, V_CESTINA, V_ELIMINA, V_RIPRISTINA, V_AGGIORNA, V_SVUOTA, V_BLOCCO, V_SFONDO, V_TUTTO, V_ASPETTO, V_PROPRIETA, V_RIORDINA };
void vista_comando(Vista *w, int comando);
bool vista_puo_incollare(void);
void apri_file(Fin *f, const char *percorso);                        // sceglie il programma giusto
void icona_app(Fin *f, const char *app, double x, double y, double lato);
void icona_elem(Fin *f, const char *dir, const Elem *e, double x, double y, double lato);
