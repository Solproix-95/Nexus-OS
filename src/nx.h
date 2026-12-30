// nx: la piccola libreria grafica di Nexus OS. Disegna con Cairo dentro finestre X11 e da' a tutti i programmi
// gli stessi colori, caratteri, icone e tasti dell'app Nexus (nexus/src/lib/ui/tema.css).
//
// Come funziona: ogni finestra (Fin) ha una sola funzione `disegna`, chiamata in due modi:
//  - f->prova = true: e' arrivato un evento (mouse, tasto). Non si disegna niente: i tasti e i campi guardano se
//    l'evento li riguarda e rispondono (tasto() torna true se l'hanno cliccato).
//  - f->prova = false: si disegna davvero, una volta sola, quando gli eventi sono finiti.
// Cosi' muovere il mouse non ridisegna niente, finche' non cambia l'elemento sotto il cursore.
#pragma once
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/extensions/XShm.h>
#include <cairo/cairo.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { double x, y, l, a; } Rett;              // l = larghezza, a = altezza
typedef struct { double r, g, b, a; } Colore;
enum { SANS, MEDIO, FORTE, MONO, TITOLI, SERIF, N_CARATTERI };
enum { SINISTRA, CENTRO, DESTRA };
enum { PIATTO, PIENO, CONTORNO, ACCESO, ROSSO };          // gli stili dei tasti (come .tasto in tema.css)
enum { NORMALE, SENZA_BORDI, FLUTTUA, TITOLO_VETRO };                    // i tipi di finestra (FLUTTUA: trasparente, per i menu)
enum { CUR_FRECCIA, CUR_MANO, CUR_TESTO, CUR_ORIZZ, CUR_VERT, CUR_DIAG1, CUR_DIAG2, N_CURSORI };

typedef struct {
  bool chiaro, vetro; char tonalita[16];
  Colore sfondo, laterale, superficie, superficie2, bolla, bordo, codice, testo, tenue, ok, attenzione, errore,
      tasto, tasto_testo, iri[3], scelto;
} Tema;

typedef struct { char t[1024]; int cur, sel; double scorri; } Campo;          // una casella di testo di una riga
typedef struct { double y, max; bool preso; double presa_y; } Scorri;          // quanto e' scesa una lista
typedef struct { const char *nome, *icona, *scorciatoia; int id; bool spento, rosso; } Voce;   // nome NULL = riga

typedef struct Fin Fin;
struct Fin {
  Window x; int l, a, pl, pa, tipo; char titolo[256];   // l, a: misure "di disegno"; pl, pa: pixel veri (l * nx_scala)
  cairo_surface_t *sup; cairo_t *c; XImage *img; XShmSegmentInfo shm; GC gc;
  void (*disegna)(Fin *); bool (*chiudi)(Fin *); void *dati;
  bool prova, sporca, intera, visibile, morta, argb; int margine;   // margine: quanto spazio lasciare in basso agli avvisi (sulla scrivania c'e' la barra)
  // l'evento di questo giro
  double mx, my, px, py; bool dentro, giu, su, giu_destro, doppio, premuto; double rotella;
  KeySym tasto; char testo[64]; unsigned mod;
  bool pezzi; Rett zone[32]; int n_zone;   // pezzi: passando il mouse si ridisegna solo dove cambia qualcosa; zone: i pezzetti da rifare al prossimo giro
  Rett caldo, caldo_prima; int cursore, cursore_prima;
  Campo *fuoco;
  // menu, dialogo e avviso, disegnati sopra al resto
  struct { bool aperto; double x, y, l; Voce v[24]; int n; int scelto; void (*fatto)(Fin *, int); } menu;
  struct { bool aperto, con_campo; char titolo[160], testo[512], tasti[3][40]; int n, rosso; Campo campo;
           void (*fatto)(Fin *, int, const char *); } dialogo;
  char avviso[256]; double avviso_fine; bool sopra_attivo, in_sopra;
  double ultimo_clic; double ucx, ucy;
};

extern double nx_scala;                                    // quanto e' grande tutto: 0.85 = 85% (Impostazioni → Schermo)
extern Display *dpy; extern int schermo; extern Window radice; extern Tema T; extern bool nx_fine;
extern bool (*nx_evento)(XEvent *);       // la usa il guscio: vede ogni evento per primo
extern void (*nx_dopo)(void);             // la usa il guscio: dopo ogni giro, per comporre lo schermo
extern void (*nx_tema_cambiato)(void);

bool nx_apri(void);
// Programmi che si aprono una volta sola. Da chiamare prima di fin_nuova: vero = ce n'e' gia' uno aperto, l'ho portato davanti (alla pagina k, se k >= 0) e questo si chiude.
bool nx_unico(const char *nome, int k);
void nx_unico_sono(Fin *f, const char *nome, void (*pagina)(int));   // dopo fin_nuova: d'ora in poi quello aperto sono io
void nx_ciclo(void);
void nx_fd(int fd, void (*fa)(void *), void *dati);
int nx_ogni(int ms, void (*fa)(void *), void *dati);     // un orologio che si ripete; torna il suo numero
void nx_ferma(int orologio);
double nx_ora(void);
Cursor nx_cursore(int tipo);
void nx_esegui(const char *const *argomenti);             // apre un programma staccato
void nx_resta(void);                                       // l'utente ha annullato la chiusura: il PC non si spegne piu'
// Nexus OS installato su questo PC, diverso da quello acceso: 0 non c'e', 1 si puo' aggiornare, 2 e' gia' aggiornato.
int nx_installato(char parte[40], char vecchia[40], char nuova[40]);
bool nx_firefox(const char *indirizzo);                    // false: il processore e' troppo vecchio (o Firefox non c'e')
void nx_nexus(const char *programma, const char *file);   // apre un programma di Nexus OS

Fin *fin_nuova(const char *titolo, const char *classe, int l, int a, int tipo, void (*disegna)(Fin *), void *dati);
void fin_mostra(Fin *f, bool si);
void fin_sposta(Fin *f, int x, int y, int l, int a);      // in pixel veri
int px(double v);                                          // da misura di disegno a pixel veri
void fin_titolo(Fin *f, const char *t);
void fin_elimina(Fin *f);
void fin_disegna_ora(Fin *f);
void sporca_zona(Fin *f, Rett r);                         // come f->sporca = true, ma si rifa' solo questo pezzetto
bool da_rifare(Fin *f, Rett r);                           // falso: questo pezzo non e' tra quelli da rifare, si puo' saltare

// aspetto
void tema_carica(void);
void tema_salva(bool chiaro, const char *tonalita);
void tema_vetro(bool si);
void tema_colori(Tema *t, bool chiaro, const char *tonalita);
Colore esa(unsigned rgb);
Colore mescola(Colore a, Colore b, double quanto_a);      // come color-mix
Colore velo(Colore c, double alfa);
char *nx_config(const char *nome, char *dove, size_t n);  // il percorso di un file di impostazioni

// disegno (non fanno niente quando f->prova)
void riemp(Fin *f, Rett r, double raggio, Colore c);
void contorno(Fin *f, Rett r, double raggio, Colore c, double spesso);
void prescelto(Fin *f, Rett r, double raggio);            // il "selezionato" di Nexus: un riquadro piu' chiaro con un filo di bordo, senza colori
void evidenzia(Fin *f, Rett r, double raggio);            // un riquadro scelto fra tanti (tema, sfondo): bordo pieno, del colore del testo
enum { LATO, FONDO, TESTATA };
void fondo(Fin *f, Rett r, int quale);                    // il fondo di vetro di una finestra: dietro si intravede lo sfondo sfocato (lo mette il guscio)
void icona(Fin *f, const char *nome, double x, double y, double lato, Colore c);
void icona_cairo(cairo_t *c, const char *nome, double x, double y, double lato, Colore col, double spesso);
void percorso_tondo(cairo_t *c, Rett r, double raggio);
double largo(int car, double misura, const char *t, int n);   // quanto e' largo un testo (n < 0: tutto)
double largo_lettera(int car, double misura, uint32_t cp);
double scrivi(Fin *f, int car, double misura, double x, double y, Colore c, const char *t, int n);
double scrivi_cairo(cairo_t *cr, int car, double misura, double x, double y, Colore c, const char *t, int n);
void scrivi_in(Fin *f, int car, double misura, Rett r, int dove, Colore c, const char *t);   // una riga, con "…" se non ci sta
double paragrafo(Fin *f, int car, double misura, Rett r, double interlinea, Colore c, const char *t);  // torna l'altezza
void taglia(Fin *f, Rett r); void ritaglio_fine(Fin *f);
void logo(cairo_t *c, double cx, double cy, double raggio, const Tema *t);   // il segno di Nexus: e' il tasto Start

// elementi con cui si interagisce
bool dentro(Rett r, double x, double y);
bool sopra(Fin *f, Rett r);
bool cliccato(Fin *f, Rett r);
bool tasto(Fin *f, Rett r, const char *ico, const char *testo, int stile);
bool tasto_spento(Fin *f, Rett r, const char *ico, const char *testo, int stile, bool spento);
void campo_metti(Campo *c, const char *t);
bool campo(Fin *f, Rett r, Campo *c, const char *segnaposto, const char *ico);    // true se il testo e' cambiato
void scorrevole(Fin *f, Rett zona, Scorri *s, double alto_tutto);
bool premuto(Fin *f, KeySym k, unsigned mod);             // la scorciatoia (la consuma)

void menu_apri(Fin *f, double x, double y, const Voce *v, int n, void (*fatto)(Fin *, int));
void dialogo_apri(Fin *f, const char *titolo, const char *testo, const char *campo_iniziale, const char *t1, const char *t2,
                  const char *t3, int rosso, void (*fatto)(Fin *, int, const char *));
void avvisa(Fin *f, const char *formato, ...) __attribute__((format(printf, 2, 3)));

// gli appunti di testo (copia e incolla), condivisi fra i programmi
void appunti_metti(const char *t, size_t n);
char *appunti_leggi(void);

// utf-8
uint32_t u8_leggi(const char *s, const char *fine, int *lungo);
int u8_avanti(const char *s, int i, int n);
int u8_indietro(const char *s, int i);
