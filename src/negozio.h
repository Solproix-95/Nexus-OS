// negozio: l'elenco delle app del Nexus Store (c'e' solo nella versione a 64 bit)
#pragma once
#include "nx.h"
typedef struct { char id[80], nome[40], cosa[100], cat[32], classe[32]; int mb; } App;
int negozio(const App **v);                      // quante sono (0: qui il negozio non c'e')
bool negozio_ha(const App *a);                   // e' installata?
void negozio_fa(const char *cosa, const App *a); // "installa", "togli" o "apri"
bool negozio_icona(cairo_t *c, const char *nome, double x, double y, double lato);   // nome: il codice o il nome della finestra; false se non e' una di queste
