// sfondo: lo sfondo della scrivania. La scelta sta in ~/.config/nexus/sfondo: "tinta:3" oppure "foto:/percorso".
#pragma once
#include "nx.h"
#define N_TINTE 8
extern const char *const NOMI_TINTE[N_TINTE];
void sfondo_leggi(char *t, size_t n);
void sfondo_salva(const char *scelta);           // salva e avvisa la scrivania
bool sfondo_disegna(cairo_t *c, double l, double a, const char *scelta);   // false = la foto non si apre (si mette la tinta 0)
cairo_surface_t *immagine_carica(const char *percorso, const char **errore);   // sta in vista.c
