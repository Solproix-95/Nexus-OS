// testo: il foglio dove si scrive (cursore, selezione, a capo automatico, annulla/ripeti). Lo usa l'editor.
#pragma once
#include "nx.h"
typedef struct { size_t pos, ntolto, nmesso; char *tolto, *messo; } Passo;
typedef struct {
  char *b; size_t n, cap, cur, sel; size_t *riga; int nr, cap_r;      // riga[i] = dove inizia la riga i sullo schermo
  double misura, larga_fatta, vuole_x, misura_fatta; int car, car_fatto; bool da_rifare, segui; unsigned long versione;
  Passo *passi; int np, cap_p, ora; bool attacca; Scorri s;
} Testo;
void testo_metti(Testo *t, char *b, size_t n);                    // prende il testo (di cui diventa proprietario)
void testo_sostituisci(Testo *t, size_t da, size_t a, const char *s, size_t n);
bool testo_annulla(Testo *t); bool testo_ripeti(Testo *t);
void testo_giro(Fin *f, Testo *t, Rett z);
bool testo_trova(Testo *t, const char *cosa, bool avanti);
void testo_copia(Testo *t, bool taglia); void testo_incolla(Testo *t);
void testo_dove(Testo *t, int *riga, int *colonna, int *parole);
