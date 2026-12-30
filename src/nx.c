// nx.c: finestre, eventi, disegno ed elementi comuni di Nexus OS (vedi nx.h per l'idea generale).
#include "nx.h"
#include "icone.h"
#include <cairo/cairo-ft.h>
#include <errno.h>
#include <fcntl.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_ADVANCES_H
#include <X11/extensions/Xrandr.h>
#include <locale.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef CARATTERI
#define CARATTERI "/usr/share/nexus/caratteri"
#endif
#define APPUNTI "/tmp/.nexus-appunti"

double nx_scala = 0.85; Display *dpy; int schermo; Window radice; Tema T; bool nx_fine;
bool (*nx_evento)(XEvent *); void (*nx_dopo)(void); void (*nx_tema_cambiato)(void);
static Atom A_CHIUDI, A_PROTOCOLLI, A_NOME, A_UTF8, A_ASPETTO;
static XIM im; static Fin *finestre[128]; static int n_fin;
static XIC ic[128];

int px(double v) { return (int)round(v * nx_scala); }
double nx_ora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }

// ---------------------------------------------------------------- utf-8
// Legge una lettera (anche accentata) e dice quanti byte occupa; un byte sbagliato vale U+FFFD e si va avanti di uno.
uint32_t u8_leggi(const char *s, const char *fine, int *lungo) {
  const unsigned char *p = (const unsigned char *)s; long resta = fine - s; int n; uint32_t c;
  if (resta <= 0) { *lungo = 0; return 0; }
  if (p[0] < 0x80) { *lungo = 1; return p[0]; }
  if (p[0] >= 0xC2 && p[0] < 0xE0) { n = 2; c = p[0] & 0x1F; } else if ((p[0] & 0xF0) == 0xE0) { n = 3; c = p[0] & 0x0F; }
  else if (p[0] >= 0xF0 && p[0] < 0xF5) { n = 4; c = p[0] & 0x07; } else { *lungo = 1; return 0xFFFD; }
  if (resta < n) { *lungo = 1; return 0xFFFD; }
  for (int i = 1; i < n; i++) { if ((p[i] & 0xC0) != 0x80) { *lungo = 1; return 0xFFFD; } c = c << 6 | (p[i] & 0x3F); }
  *lungo = n; return c;
}
int u8_avanti(const char *s, int i, int n) { int l; if (i >= n) return n; u8_leggi(s + i, s + n, &l); return i + l; }
int u8_indietro(const char *s, int i) { if (i <= 0) return 0; int k = i - 1; while (k > 0 && i - k < 4 && (s[k] & 0xC0) == 0x80) k--; return k; }

// ---------------------------------------------------------------- colori e tema
Colore esa(unsigned v) { return (Colore){(v >> 16 & 255) / 255.0, (v >> 8 & 255) / 255.0, (v & 255) / 255.0, 1}; }
Colore mescola(Colore a, Colore b, double q) { return (Colore){a.r * q + b.r * (1 - q), a.g * q + b.g * (1 - q), a.b * q + b.b * (1 - q), 1}; }
Colore velo(Colore c, double alfa) { c.a *= alfa; return c; }

// I colori di tema.css: il tema scuro o chiaro, e la tonalita' che cambia solo le superfici.
void tema_colori(Tema *t, bool chiaro, const char *ton) {
  static const struct { const char *nome; bool chiaro; unsigned c[7]; } TON[] = {
      {"nexus", false, {0x07070a, 0x0b0b0e, 0x111115, 0x16161b, 0x19191f, 0x1f1e26, 0x0a0a0d}},
      {"notte", false, {0x080b13, 0x0c1019, 0x121826, 0x172031, 0x1a2335, 0x1e2738, 0x0a0e17}},
      {"grafite", false, {0x1e1e1e, 0x181818, 0x252526, 0x2d2d30, 0x2f2f33, 0x333338, 0x1f1f1f}},
      {"prugna", false, {0x0e0a12, 0x120d18, 0x1a1322, 0x20182a, 0x241b2f, 0x2a2036, 0x100b15}},
      {"nexus", true, {0xe6e4de, 0xdddad3, 0xefede8, 0xeae8e2, 0xd8d5cd, 0xcdc9c0, 0xdfdcd5}},
      {"neve", true, {0xf3f4f6, 0xe9ebee, 0xfafafb, 0xf0f1f4, 0xe3e5ea, 0xd5d8de, 0xeceef1}},
      {"sabbia", true, {0xece3d2, 0xe3d8c4, 0xf3ecdf, 0xefe6d6, 0xddd1bb, 0xd2c4aa, 0xe6dcc9}},
      {"cielo", true, {0xe1e8ef, 0xd7e0e9, 0xeaf0f5, 0xe4ebf2, 0xd0dbe6, 0xc3cfdb, 0xdbe3eb}}};
  int k = chiaro ? 4 : 0;
  for (int i = 0; i < 8; i++) if (TON[i].chiaro == chiaro && !strcmp(TON[i].nome, ton)) k = i;
  const unsigned *c = TON[k].c;
  t->chiaro = chiaro; snprintf(t->tonalita, sizeof t->tonalita, "%s", TON[k].nome);
  t->sfondo = esa(c[0]); t->laterale = esa(c[1]); t->superficie = esa(c[2]); t->superficie2 = esa(c[3]);
  t->bolla = esa(c[4]); t->bordo = esa(c[5]); t->codice = esa(c[6]);
  if (!chiaro) {
    t->testo = esa(0xece9e3); t->tenue = esa(0xa7a4ae); t->ok = esa(0x6fcf8f); t->attenzione = esa(0xf0b45e); t->errore = esa(0xffb4a6);
    t->tasto = esa(0xf1ede4); t->tasto_testo = esa(0x0b0b0e);
    t->iri[0] = esa(0xff5f86); t->iri[1] = esa(0xffb46a); t->iri[2] = esa(0x6fd3ff);
    t->scelto = mescola(t->testo, t->superficie, 0.16);
  } else {
    t->testo = esa(0x121116); t->tenue = esa(0x4d4b53); t->ok = esa(0x3d7a47); t->attenzione = esa(0xa86a10); t->errore = esa(0x8e2f1d);
    t->tasto = esa(0x121116); t->tasto_testo = esa(0xf6f4ef);
    t->iri[0] = esa(0xe0315f); t->iri[1] = esa(0xd77b16); t->iri[2] = esa(0x0a86b8);
    t->scelto = mescola(esa(0xffffff), t->superficie, 0.7);
  }
}
char *nx_config(const char *nome, char *dove, size_t n) {
  const char *casa = getenv("HOME"); char d[512];
  snprintf(d, sizeof d, "%s/.config", casa ? casa : "/tmp"); mkdir(d, 0700);
  snprintf(d, sizeof d, "%s/.config/nexus", casa ? casa : "/tmp"); mkdir(d, 0700);
  snprintf(dove, n, "%s/%s", d, nome); return dove;
}
void tema_carica(void) {
  char p[600], a[32] = "scuro", b[32] = "nexus", v[32] = "vetro"; FILE *f = fopen(nx_config("aspetto", p, sizeof p), "r");
  if (f) { if (fscanf(f, "%31s %31s %31s", a, b, v) < 1) snprintf(a, sizeof a, "scuro"); fclose(f); }
  tema_colori(&T, !strcmp(a, "chiaro"), b); T.vetro = strcmp(v, "pieno") != 0;
  // la grandezza: scelta dall'utente, o automatica secondo lo schermo (sui monitor molto fitti tutto sarebbe minuscolo)
  int g = 0; if ((f = fopen(nx_config("grandezza", p, sizeof p), "r"))) { if (fscanf(f, "%d", &g) != 1) g = 0; fclose(f); }
  if (g < 60 || g > 250) {   // quanti puntini per pollice ha lo schermo: 96 e' un monitor normale, un portatile moderno ne ha 160-250
    Window r; int x, y; unsigned l = 0, h = 0, k, d; XGetGeometry(dpy, radice, &r, &x, &y, &l, &h, &k, &d); double ppi = 0; XRRScreenResources *q = XRRGetScreenResourcesCurrent(dpy, radice);
    for (int i = 0; q && i < q->noutput && !ppi; i++) { XRROutputInfo *o = XRRGetOutputInfo(dpy, q, q->outputs[i]); if (o && o->connection == RR_Connected && o->crtc && o->mm_width > 150 && o->mm_height > 90) { XRRCrtcInfo *c = XRRGetCrtcInfo(dpy, q, o->crtc); if (c && c->width) ppi = c->width / (o->mm_width / 25.4); if (c) XRRFreeCrtcInfo(c); } if (o) XRRFreeOutputInfo(o); } if (q) XRRFreeScreenResources(q);
    if (ppi < 60 || ppi > 500) ppi = h > 2000 ? 200 : h > 1500 ? 160 : 96; g = ppi <= 115 ? 85 : (int)round(85 * pow(ppi / 96, 0.62) / 5) * 5;
  }
  nx_scala = g / 100.0;
}
void tema_vetro(bool si) { T.vetro = si; tema_salva(T.chiaro, T.tonalita); }
// Salva l'aspetto e avvisa tutti i programmi aperti (una proprieta' della finestra radice: chi la guarda ricarica i colori).
void tema_salva(bool chiaro, const char *ton) {
  char p[600], q[610]; nx_config("aspetto", p, sizeof p); snprintf(q, sizeof q, "%s.nuovo", p);
  FILE *f = fopen(q, "w"); if (!f) return;
  fprintf(f, "%s %s %s\n", chiaro ? "chiaro" : "scuro", ton, T.vetro ? "vetro" : "pieno"); fflush(f); fsync(fileno(f)); fclose(f); rename(q, p);
  XChangeProperty(dpy, radice, A_ASPETTO, XA_STRING, 8, PropModeReplace, (unsigned char *)ton, strlen(ton)); XFlush(dpy);
}

// ---------------------------------------------------------------- caratteri
static FT_Library ftl;
static struct { FT_Face ft; cairo_font_face_t *cairo; float *passo; } car[N_CARATTERI + 1];   // l'ultimo e' la riserva
static bool carica_carattere(int i, const char *nome) {
  char p[300]; const char *d = getenv("NEXUS_CARATTERI"); snprintf(p, sizeof p, "%s/%s", d ? d : CARATTERI, nome);
  if (FT_New_Face(ftl, p, 0, &car[i].ft)) { fprintf(stderr, "nexus: manca il carattere %s\n", p); return false; }
  car[i].cairo = cairo_ft_font_face_create_for_ft_face(car[i].ft, FT_LOAD_NO_HINTING); return true;
}
// Quale carattere ha il disegno di questa lettera: quello chiesto o la riserva.
static int chi_ce_l_ha(int c, uint32_t cp, FT_UInt *g) {
  *g = FT_Get_Char_Index(car[c].ft, cp); if (*g || cp < 0x250) return c;
  FT_UInt r = FT_Get_Char_Index(car[N_CARATTERI].ft, cp); if (r) { *g = r; return N_CARATTERI; }
  return c;
}
static double passo(int c, uint32_t cp, FT_UInt g) {
  if (cp < 0x250) { if (!car[c].passo) { car[c].passo = malloc(0x250 * sizeof(float)); for (int i = 0; i < 0x250; i++) car[c].passo[i] = -1; }
    if (car[c].passo[cp] >= 0) return car[c].passo[cp]; }
  FT_Fixed v = 0; FT_Get_Advance(car[c].ft, g, FT_LOAD_NO_SCALE, &v); double r = (double)v / car[c].ft->units_per_EM;
  if (cp < 0x250) car[c].passo[cp] = r;
  return r;
}
double largo_lettera(int c, double mis, uint32_t cp) {
  if (cp < 0x250 && car[c].passo && car[c].passo[cp] >= 0) return car[c].passo[cp] * mis;
  FT_UInt g; int k = chi_ce_l_ha(c, cp, &g); return passo(k, cp, g) * mis;
}
double largo(int c, double mis, const char *t, int n) {
  const char *f = t + (n < 0 ? (int)strlen(t) : n); double x = 0; int l;
  while (t < f) { uint32_t cp = u8_leggi(t, f, &l); x += largo_lettera(c, mis, cp); t += l; }
  return x;
}
static double stretta(int c) { return c == TITOLI ? -0.02 : 0; }   // i titoli hanno le lettere un po' piu' vicine, come sul sito
double scrivi_cairo(cairo_t *cr, int c, double mis, double x, double y, Colore col, const char *t, int n) {
  const char *f = t + (n < 0 ? (int)strlen(t) : n); cairo_glyph_t g[256]; int k = 0, ora = -1, l;
  cairo_set_source_rgba(cr, col.r, col.g, col.b, col.a); cairo_set_font_size(cr, mis);
  while (t < f) {
    uint32_t cp = u8_leggi(t, f, &l); FT_UInt i; int q = chi_ce_l_ha(c, cp, &i);
    if (q != ora || k == 256) { if (k) cairo_show_glyphs(cr, g, k); k = 0; if (q != ora) cairo_set_font_face(cr, car[q].cairo); ora = q; }
    g[k++] = (cairo_glyph_t){i, x, y}; x += (passo(q, cp, i) + stretta(c)) * mis; t += l;
  }
  if (k) cairo_show_glyphs(cr, g, k);
  return x;
}
double scrivi(Fin *f, int c, double mis, double x, double y, Colore col, const char *t, int n) { return f->prova ? x : scrivi_cairo(f->c, c, mis, x, round(y * nx_scala) / nx_scala, col, t, n); }
void scrivi_in(Fin *f, int c, double mis, Rett r, int dove, Colore col, const char *t) {
  if (f->prova || r.l <= 0) return;
  int n = strlen(t); double w = largo(c, mis, t, n) + stretta(c) * mis * n; char b[1100];
  if (w > r.l + 0.5) {   // non ci sta: si taglia con "…"
    double p = largo(c, mis, "…", -1); int i = 0; w = 0;
    while (i < n && i < 1000) { int k = u8_avanti(t, i, n); double q = largo(c, mis, t + i, k - i); if (w + q + p > r.l) break; w += q; i = k; }
    memcpy(b, t, i); strcpy(b + i, "…"); t = b; n = strlen(b); w += p;
  }
  double x = dove == SINISTRA ? r.x : dove == CENTRO ? r.x + (r.l - w) / 2 : r.x + r.l - w;
  scrivi(f, c, mis, round(x), round(r.y + r.a / 2 + mis * 0.355), col, t, n);
}
double paragrafo(Fin *f, int c, double mis, Rett r, double inter, Colore col, const char *t) {
  double y = r.y; const char *p = t;
  while (*p) {
    const char *q = p, *spazio = NULL; double w = 0; int l;
    while (*q && *q != '\n') { uint32_t cp = u8_leggi(q, q + strlen(q), &l); w += largo_lettera(c, mis, cp); if (w > r.l && q > p) break; if (cp == ' ') spazio = q; q += l; }
    if (*q && *q != '\n' && spazio) q = spazio;
    scrivi(f, c, mis, r.x, round(y + mis), col, p, q - p); y += inter; p = q; while (*p == ' ') p++; if (*p == '\n') p++;
  }
  return y - r.y;
}

// ---------------------------------------------------------------- forme
void percorso_tondo(cairo_t *c, Rett r, double k) {
  k = fmin(k, fmin(r.l, r.a) / 2); cairo_new_sub_path(c);
  if (k <= 0) { cairo_rectangle(c, r.x, r.y, r.l, r.a); return; }
  cairo_arc(c, r.x + r.l - k, r.y + k, k, -M_PI / 2, 0); cairo_arc(c, r.x + r.l - k, r.y + r.a - k, k, 0, M_PI / 2);
  cairo_arc(c, r.x + k, r.y + r.a - k, k, M_PI / 2, M_PI); cairo_arc(c, r.x + k, r.y + k, k, M_PI, 1.5 * M_PI); cairo_close_path(c);
}
// Quanto e' tondo un angolo: lo stile e' squadrato (0.2.0), quindi dei raggi scritti nel codice si tiene un terzo. Restano tondi solo pallini e barrette.
static double angolo(Rett r, double k) { return fmin(r.l, r.a) <= 10 ? k : fmin(6, round(k * 0.36)); }
// Le misure cadono sempre su pixel interi, anche con la scala: cosi' bordi e righe restano nitidi.
static Rett netto(Rett r) { double x = round(r.x * nx_scala), y = round(r.y * nx_scala), l = round((r.x + r.l) * nx_scala) - x, a = round((r.y + r.a) * nx_scala) - y; return (Rett){x, y, r.l > 0 ? fmax(1, l) : 0, r.a > 0 ? fmax(1, a) : 0}; }
void riemp(Fin *f, Rett r, double k, Colore c) {
  if (f->prova) return;
  k = angolo(r, k) * nx_scala; r = netto(r); cairo_save(f->c); cairo_identity_matrix(f->c); cairo_set_source_rgba(f->c, c.r, c.g, c.b, c.a); percorso_tondo(f->c, r, k); cairo_fill(f->c); cairo_restore(f->c);
}
void contorno(Fin *f, Rett r, double k, Colore c, double s) {
  if (f->prova) return;
  k = angolo(r, k) * nx_scala; r = netto(r); s = fmax(1, round(s * nx_scala)); cairo_save(f->c); cairo_identity_matrix(f->c); cairo_set_source_rgba(f->c, c.r, c.g, c.b, c.a); cairo_set_line_width(f->c, s); percorso_tondo(f->c, (Rett){r.x + s / 2, r.y + s / 2, r.l - s, r.a - s}, fmax(0, k - s / 2)); cairo_stroke(f->c); cairo_restore(f->c);
}
static cairo_pattern_t *arcobaleno(double x0, double y0, double x1, double y1, const Tema *t) {
  cairo_pattern_t *p = cairo_pattern_create_linear(x0, y0, x1, y1);
  for (int i = 0; i < 3; i++) cairo_pattern_add_color_stop_rgb(p, i / 2.0, t->iri[i].r, t->iri[i].g, t->iri[i].b);
  return p;
}
void prescelto(Fin *f, Rett r, double k) { riemp(f, r, k, T.chiaro ? velo(esa(0xffffff), 0.75) : velo(T.testo, 0.13)); contorno(f, r, k, velo(T.testo, T.chiaro ? 0.12 : 0.15), 1); }
void evidenzia(Fin *f, Rett r, double k) { contorno(f, r, k, T.testo, 2); }
// Il colore del vetro (come --vetro del sito: scuro al 72%): si mette al posto di quello che c'e', non sopra, cosi' due strati non si sommano.
void fondo(Fin *f, Rett r, int q) {
  if (f->prova) return;
  static const double alfa[] = {0.60, 0.76, 0.60}; Colore c = q == FONDO ? T.sfondo : T.laterale; double a = f->argb && T.vetro ? alfa[q] + (T.chiaro ? 0.06 : 0) : 1; cairo_save(f->c); cairo_set_operator(f->c, CAIRO_OPERATOR_SOURCE); cairo_identity_matrix(f->c); r = netto(r); cairo_set_source_rgba(f->c, c.r, c.g, c.b, a); cairo_rectangle(f->c, r.x, r.y, r.l, r.a); cairo_fill(f->c); cairo_restore(f->c);
}
void taglia(Fin *f, Rett r) { if (f->prova) return; cairo_save(f->c); r = netto(r); cairo_matrix_t m; cairo_get_matrix(f->c, &m); cairo_identity_matrix(f->c); cairo_rectangle(f->c, r.x, r.y, r.l, r.a); cairo_clip(f->c); cairo_set_matrix(f->c, &m); }
void ritaglio_fine(Fin *f) { if (!f->prova) cairo_restore(f->c); }

// Il segno di Nexus: un cerchio nero con l'anello arcobaleno.
void logo(cairo_t *c, double cx, double cy, double r, const Tema *t) {
  cairo_arc(c, cx, cy, r, 0, 2 * M_PI); cairo_set_source_rgb(c, 0.02, 0.02, 0.027); cairo_fill_preserve(c);
  cairo_pattern_t *p = arcobaleno(cx - r * 0.7, cy - r * 0.7, cx + r * 0.7, cy + r * 0.7, t); cairo_set_source(c, p); cairo_pattern_destroy(p);
  cairo_set_line_width(c, fmax(1.6, r * 0.1)); cairo_stroke(c);
}

// ---------------------------------------------------------------- icone: un piccolo lettore di SVG (path, rect, circle)
static double num(const char **p) { while (**p == ' ' || **p == ',') (*p)++; char *f; const char *s = *p; double v; char b[32]; int i = 0;
  // i numeri SVG possono stare attaccati ("1.5.7", "2-3"): si legge a mano fino al secondo punto o segno
  bool punto = false; f = b; if (*s == '-' || *s == '+') *f++ = *s++;
  while (i++ < 28 && ((*s >= '0' && *s <= '9') || (*s == '.' && !punto))) { if (*s == '.') punto = true; *f++ = *s++; }
  *f = 0; *p = s; v = strtod(b, NULL); return v; }
static double bandiera(const char **p) { while (**p == ' ' || **p == ',') (*p)++; return *(*p)++ - '0'; }
// L'arco dell'SVG (da un punto all'altro) trasformato in quello di Cairo (centro e angoli).
static void arco(cairo_t *c, double x1, double y1, double rx, double ry, double gradi, bool grande, bool verso, double x2, double y2) {
  if (rx <= 0 || ry <= 0) { cairo_line_to(c, x2, y2); return; }
  double f = gradi * M_PI / 180, cf = cos(f), sf = sin(f), dx = (x1 - x2) / 2, dy = (y1 - y2) / 2, a = cf * dx + sf * dy, b = -sf * dx + cf * dy;
  double k = a * a / (rx * rx) + b * b / (ry * ry); if (k > 1) { rx *= sqrt(k); ry *= sqrt(k); }
  double q = (rx * rx * ry * ry - rx * rx * b * b - ry * ry * a * a) / (rx * rx * b * b + ry * ry * a * a); q = sqrt(fmax(0, q)) * (grande == verso ? -1 : 1);
  double cxp = q * rx * b / ry, cyp = -q * ry * a / rx, cx = cf * cxp - sf * cyp + (x1 + x2) / 2, cy = sf * cxp + cf * cyp + (y1 + y2) / 2;
  double t1 = atan2((b - cyp) / ry, (a - cxp) / rx), t2 = atan2((-b - cyp) / ry, (-a - cxp) / rx);
  cairo_save(c); cairo_translate(c, cx, cy); cairo_rotate(c, f); cairo_scale(c, rx, ry);
  if (verso) cairo_arc(c, 0, 0, 1, t1, t2); else cairo_arc_negative(c, 0, 0, 1, t1, t2);
  cairo_restore(c);
}
static void svg_path(cairo_t *c, const char *p) {
  double x = 0, y = 0, sx = 0, sy = 0, kx = 0, ky = 0; char cmd = 0, prima = 0;
  while (*p && *p != '"') {
    while (*p == ' ' || *p == ',') p++;
    if (*p == '"' || !*p) break;
    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) cmd = *p++; else if (cmd == 'm') cmd = 'l'; else if (cmd == 'M') cmd = 'L'; else if (cmd == 'z' || cmd == 'Z' || !cmd) return;
    bool r = cmd >= 'a'; double ox = r ? x : 0, oy = r ? y : 0;
    switch (cmd | 32) {
      case 'm': x = ox + num(&p); y = oy + num(&p); cairo_move_to(c, x, y); sx = x; sy = y; break;
      case 'l': x = ox + num(&p); y = oy + num(&p); cairo_line_to(c, x, y); if (cairo_has_current_point(c)) {} break;
      case 'h': x = ox + num(&p); cairo_line_to(c, x, y); break;
      case 'v': y = oy + num(&p); cairo_line_to(c, x, y); break;
      case 'c': case 's': {
        double a, b, d, e;
        if ((cmd | 32) == 'c') { a = ox + num(&p); b = oy + num(&p); }
        else { bool cs = (prima | 32) == 'c' || (prima | 32) == 's'; a = cs ? 2 * x - kx : x; b = cs ? 2 * y - ky : y; }
        d = ox + num(&p); e = oy + num(&p); x = ox + num(&p); y = oy + num(&p); cairo_curve_to(c, a, b, d, e, x, y); kx = d; ky = e; break; }
      case 'a': { double rx = num(&p), ry = num(&p), g = num(&p); bool gr = bandiera(&p), ve = bandiera(&p); double nx = ox + num(&p), ny = oy + num(&p);
        arco(c, x, y, rx, ry, g, gr, ve, nx, ny); x = nx; y = ny; break; }
      case 'z': cairo_close_path(c); x = sx; y = sy; cairo_move_to(c, x, y); break;
      default: return;
    }
    prima = cmd;
  }
}
static double attributo(const char *e, const char *nome, double v) { char b[24]; snprintf(b, sizeof b, " %s=\"", nome); const char *fine = strchr(e, '>'), *p = strstr(e, b);
  return p && p < fine ? strtod(p + strlen(b), NULL) : v; }
void icona_cairo(cairo_t *c, const char *nome, double x, double y, double lato, Colore col, double spesso) {
  const char *s = NULL; for (size_t i = 0; i < sizeof ICONE / sizeof *ICONE; i++) if (!strcmp(ICONE[i].nome, nome)) { s = ICONE[i].svg; break; }
  if (!s) return;
  cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, lato / 24, lato / 24); cairo_set_source_rgba(c, col.r, col.g, col.b, col.a);
  cairo_set_line_width(c, spesso); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND); cairo_new_path(c);
  for (const char *p = s; (p = strchr(p, '<')); p++) {
    if (!strncmp(p, "<path", 5)) svg_path(c, strstr(p, " d=\"") + 4);
    else if (!strncmp(p, "<rect", 5)) percorso_tondo(c, (Rett){attributo(p, "x", 0), attributo(p, "y", 0), attributo(p, "width", 0), attributo(p, "height", 0)}, attributo(p, "rx", 0));
    else if (!strncmp(p, "<circle", 7)) { cairo_new_sub_path(c); cairo_arc(c, attributo(p, "cx", 0), attributo(p, "cy", 0), attributo(p, "r", 0), 0, 2 * M_PI); }
  }
  cairo_stroke(c); cairo_restore(c);
}
void icona(Fin *f, const char *nome, double x, double y, double lato, Colore c) { if (!f->prova) icona_cairo(f->c, nome, round(x * nx_scala) / nx_scala, round(y * nx_scala) / nx_scala, lato, c, 1.9); }

// ---------------------------------------------------------------- interazione
bool dentro(Rett r, double x, double y) { return x >= r.x && y >= r.y && x < r.x + r.l && y < r.y + r.a; }
bool sopra(Fin *f, Rett r) {
  if (f->sopra_attivo && !f->in_sopra) return false;           // c'e' un menu o una finestrella aperta sopra
  if (!f->dentro || !dentro(r, f->mx, f->my)) return false;
  if (f->premuto && !dentro(r, f->px, f->py)) return false;    // sto trascinando da un'altra parte
  if (f->prova) f->caldo = r;
  return true;
}
bool cliccato(Fin *f, Rett r) { bool s = sopra(f, r); if (s && f->prova && f->su && dentro(r, f->px, f->py)) { f->su = false; return true; } return false; }
bool premuto(Fin *f, KeySym k, unsigned mod) {
  if (!f->prova || !f->tasto || (f->sopra_attivo && !f->in_sopra)) return false;
  KeySym t = f->tasto; if (t >= XK_A && t <= XK_Z) t += 32;
  if (t != k || (f->mod & (ShiftMask | ControlMask | Mod1Mask)) != mod) return false;
  f->tasto = 0; f->testo[0] = 0; return true;
}
bool tasto_spento(Fin *f, Rett r, const char *ico, const char *testo, int stile, bool spento) {
  bool s = !spento && sopra(f, r), giu = s && f->premuto;
  if (!f->prova) {
    Colore t = T.tenue; double k = 8;
    if (stile == PIENO) { riemp(f, r, k, s ? mescola(T.tasto, T.tenue, giu ? 0.75 : 0.9) : T.tasto); t = T.tasto_testo; }
    else if (stile == ROSSO) { riemp(f, r, k, velo(T.errore, s ? 1 : 0.9)); t = T.sfondo; }
    else if (stile == ACCESO) { prescelto(f, r, k); t = T.testo; }
    else { if (stile == CONTORNO) { riemp(f, r, k, velo(T.testo, 0.05)); contorno(f, r, k, velo(T.testo, s ? 0.26 : 0.13), 1); t = T.testo; }
      if (s) { riemp(f, r, k, velo(T.testo, giu ? 0.11 : 0.07)); t = T.testo; } }
    if (spento) t = velo(t, 0.4);
    double li = ico ? 17 : 0, lt = testo ? largo(stile == PIENO || stile == ROSSO ? FORTE : MEDIO, 13.5, testo, -1) : 0, sp = ico && testo ? 8 : 0, x = r.x + (r.l - li - lt - sp) / 2;
    if (ico) icona(f, ico, x, r.y + (r.a - 17) / 2, 17, t);
    if (testo) scrivi_in(f, stile == PIENO || stile == ROSSO ? FORTE : MEDIO, 13.5, (Rett){lt + li + sp > r.l - 12 ? r.x + 8 + li + sp : x + li + sp, r.y, fmin(lt + 4, r.l - li - sp - 12), r.a}, SINISTRA, t, testo);
  }
  return !spento && cliccato(f, r);
}
bool tasto(Fin *f, Rett r, const char *ico, const char *testo, int stile) { return tasto_spento(f, r, ico, testo, stile, false); }

// --- la casella di testo di una riga
void campo_metti(Campo *c, const char *t) { snprintf(c->t, sizeof c->t, "%s", t); c->cur = strlen(c->t); c->sel = 0; c->scorri = 0; }
static void campo_togli(Campo *c) { int a = c->cur < c->sel ? c->cur : c->sel, b = c->cur < c->sel ? c->sel : c->cur; memmove(c->t + a, c->t + b, strlen(c->t + b) + 1); c->cur = c->sel = a; }
static void campo_inserisci(Campo *c, const char *s) {
  campo_togli(c); size_t n = strlen(s), k = strlen(c->t); if (k + n >= sizeof c->t) return;
  memmove(c->t + c->cur + n, c->t + c->cur, k - c->cur + 1); memcpy(c->t + c->cur, s, n); c->cur += n; c->sel = c->cur;
}
static int campo_dove(Campo *c, double x) { int i = 0, n = strlen(c->t); double w = 0; while (i < n) { int k = u8_avanti(c->t, i, n); double q = largo(SANS, 14, c->t + i, k - i); if (w + q / 2 > x) break; w += q; i = k; } return i; }
static bool campo_tasto(Fin *f, Campo *c) {
  KeySym k = f->tasto; bool sh = f->mod & ShiftMask, ct = f->mod & ControlMask; int n = strlen(c->t), prima = n; bool muove = true, cambia = false;
  if (!k) return false;
  if (k >= XK_A && k <= XK_Z) k += 32;
  if (k == XK_Left) c->cur = !sh && c->cur != c->sel ? (c->cur < c->sel ? c->cur : c->sel) : u8_indietro(c->t, c->cur);
  else if (k == XK_Right) c->cur = !sh && c->cur != c->sel ? (c->cur > c->sel ? c->cur : c->sel) : u8_avanti(c->t, c->cur, n);
  else if (k == XK_Home) c->cur = 0; else if (k == XK_End) c->cur = n; else muove = false;
  if (muove) { if (!sh) c->sel = c->cur; }
  else if (k == XK_BackSpace) { if (c->cur == c->sel) c->sel = u8_indietro(c->t, c->cur); campo_togli(c); cambia = true; }
  else if (k == XK_Delete) { if (c->cur == c->sel) c->sel = u8_avanti(c->t, c->cur, n); campo_togli(c); cambia = true; }
  else if (ct && k == XK_a) { c->sel = 0; c->cur = n; }
  else if (ct && (k == XK_c || k == XK_x)) { int a = c->cur < c->sel ? c->cur : c->sel, b = c->cur < c->sel ? c->sel : c->cur; if (b > a) appunti_metti(c->t + a, b - a); if (k == XK_x) { campo_togli(c); cambia = true; } }
  else if (ct && k == XK_v) { char *s = appunti_leggi(); if (s) { s[strcspn(s, "\r\n")] = 0; campo_inserisci(c, s); free(s); cambia = true; } }
  else if (!ct && !(f->mod & Mod1Mask) && (unsigned char)f->testo[0] >= 32 && f->testo[0] != 127) { campo_inserisci(c, f->testo); cambia = true; }
  else return false;   // non e' per me (Invio, Esc, scorciatoie)
  f->tasto = 0; f->testo[0] = 0; (void)prima; return cambia;
}
bool campo(Fin *f, Rett r, Campo *c, const char *segna, const char *ico) {
  double x0 = r.x + (ico ? 36 : 12), lar = r.x + r.l - 10 - x0; bool cambia = false, fuoco = f->fuoco == c, s = sopra(f, r);
  if (f->prova) {
    if (s) f->cursore = CUR_TESTO;
    if (f->giu && s) { f->fuoco = c; c->cur = campo_dove(c, f->mx - x0 + c->scorri); if (!(f->mod & ShiftMask)) c->sel = c->cur; if (f->doppio) { c->sel = 0; c->cur = strlen(c->t); } f->sporca = true; }
    else if (f->premuto && s && fuoco && !f->giu) { int q = campo_dove(c, f->mx - x0 + c->scorri); if (q != c->cur) { c->cur = q; f->sporca = true; } }
    else if (f->giu && !s && fuoco && !(f->sopra_attivo && !f->in_sopra) && !f->dialogo.aperto) { f->fuoco = NULL; f->sporca = true; }
    if (f->fuoco == c && !(f->sopra_attivo && !f->in_sopra)) cambia = campo_tasto(f, c);
    double w = largo(SANS, 14, c->t, c->cur); if (w - c->scorri > lar) c->scorri = w - lar; if (w < c->scorri) c->scorri = w;
    return cambia;
  }
  riemp(f, r, 9, velo(T.chiaro ? esa(0xffffff) : esa(0x000000), T.chiaro ? 0.5 : 0.28)); if (fuoco) contorno(f, (Rett){r.x - 2.5, r.y - 2.5, r.l + 5, r.a + 5}, 11, velo(T.testo, 0.08), 3);
  contorno(f, r, 9, velo(T.testo, fuoco ? 0.45 : 0.13), 1);
  if (ico) icona(f, ico, r.x + 12, r.y + (r.a - 15) / 2, 15, T.tenue);
  taglia(f, (Rett){x0 - 1, r.y, lar + 3, r.a});
  double base = round(r.y + r.a / 2 + 5);
  if (!c->t[0]) scrivi(f, SANS, 14, x0 + (fuoco ? 3 : 0), base, velo(T.tenue, 0.75), segna, -1);
  if (fuoco && c->cur != c->sel) { int a = c->cur < c->sel ? c->cur : c->sel, b = c->cur < c->sel ? c->sel : c->cur; double xa = largo(SANS, 14, c->t, a), xb = largo(SANS, 14, c->t, b); riemp(f, (Rett){x0 + xa - c->scorri, r.y + r.a / 2 - 10, xb - xa, 20}, 2, velo(T.iri[2], 0.32)); }
  scrivi(f, SANS, 14, x0 - c->scorri, base, T.testo, c->t, -1);
  if (fuoco) riemp(f, (Rett){round(x0 + largo(SANS, 14, c->t, c->cur) - c->scorri), r.y + r.a / 2 - 9, 1.4, 18}, 0, T.testo);
  ritaglio_fine(f); return false;
}

// --- la barra per scorrere, sottile come nell'app
void scorrevole(Fin *f, Rett z, Scorri *s, double alto) {
  s->max = fmax(0, alto - z.a); bool blocco = f->sopra_attivo && !f->in_sopra;
  if (f->prova && !blocco) {
    if (f->rotella && dentro(z, f->mx, f->my)) { double y = s->y; s->y += f->rotella * 64; f->rotella = 0; if (s->y < 0) s->y = 0; if (s->y > s->max) s->y = s->max; if (y != s->y) f->sporca = true; }
  }
  if (s->y > s->max) s->y = s->max;
  if (s->y < 0) s->y = 0;
  if (s->max <= 0) { s->preso = false; return; }
  double h = fmax(36, z.a * z.a / alto), y = z.y + (z.a - h) * s->y / s->max; Rett binario = {z.x + z.l - 12, z.y, 12, z.a}, m = {z.x + z.l - 9, y + 3, 6, h - 6};
  if (f->prova) {
    if (sopra(f, binario) && f->giu) { s->preso = true; s->presa_y = dentro((Rett){binario.x, y, 12, h}, f->mx, f->my) ? f->my - y : h / 2; f->giu = false; f->sporca = true; }
    if (!f->premuto && !f->su) s->preso = false;
    if (s->preso) { double q = (f->my - s->presa_y - z.y) / (z.a - h) * s->max; q = fmax(0, fmin(s->max, q)); if (q != s->y) { s->y = q; f->sporca = true; } if (f->su) { s->preso = false; f->su = false; } }
  } else riemp(f, m, 3, velo(T.tenue, s->preso || sopra(f, binario) ? 0.6 : 0.3));
}

// ---------------------------------------------------------------- menu, finestrelle e avvisi (sopra a tutto)
void menu_apri(Fin *f, double x, double y, const Voce *v, int n, void (*fatto)(Fin *, int)) {
  if (n > 24) n = 24;
  memcpy(f->menu.v, v, n * sizeof *v); f->menu.n = n; f->menu.fatto = fatto; f->menu.aperto = true; f->menu.scelto = -1;
  double l = 190, a = 10; for (int i = 0; i < n; i++) { if (!v[i].nome) { a += 9; continue; } a += 34; double w = largo(SANS, 13.5, v[i].nome, -1) + 58 + (v[i].scorciatoia ? largo(MONO, 11, v[i].scorciatoia, -1) + 24 : 0); if (w > l) l = w; }
  if (x + l > f->l - 6) x = fmax(6, f->l - 6 - l);
  if (y + a > f->a - 6) y = fmax(6, y - a > 6 ? y - a : f->a - 6 - a);
  f->menu.x = round(x); f->menu.y = round(y); f->menu.l = ceil(l); f->sporca = true;
}
static void menu_giro(Fin *f) {
  double x = f->menu.x, y = f->menu.y, l = f->menu.l, a = 10; for (int i = 0; i < f->menu.n; i++) a += f->menu.v[i].nome ? 34 : 9;
  Rett r = {x, y, l, a}; int fatto = -1;
  if (f->prova) {
    if ((f->giu || f->giu_destro) && !dentro(r, f->mx, f->my)) { f->menu.aperto = false; f->giu = f->giu_destro = f->su = false; f->sporca = true; return; }
    int d = f->tasto == XK_Down ? 1 : f->tasto == XK_Up ? -1 : 0;
    if (d) { int k = f->menu.scelto < 0 && d < 0 ? 0 : f->menu.scelto, giri = 0; do { k = (k + d + f->menu.n) % f->menu.n; } while ((!f->menu.v[k].nome || f->menu.v[k].spento) && giri++ < 30); f->menu.scelto = k; }
    if (f->tasto == XK_Escape) { f->menu.aperto = false; f->tasto = 0; return; }
    if (f->tasto == XK_Return && f->menu.scelto >= 0) fatto = f->menu.v[f->menu.scelto].id;
    f->tasto = 0; f->testo[0] = 0;
  } else {
    for (int i = 5; i > 0; i--) riemp(f, (Rett){x - i, y - i + 3, l + 2 * i, a + 2 * i}, 14 + i, velo(esa(0), T.chiaro ? 0.03 : 0.10));
    riemp(f, r, 12, velo(T.superficie2, 0.93)); contorno(f, r, 12, velo(T.testo, 0.16), 1);
  }
  y += 5;
  for (int i = 0; i < f->menu.n; i++) {
    Voce *v = &f->menu.v[i];
    if (!v->nome) { riemp(f, (Rett){x + 12, y + 4, l - 24, 1}, 0, velo(T.testo, 0.12)); y += 9; continue; }
    Rett q = {x + 5, y, l - 10, 34}; bool s = !v->spento && sopra(f, q); Colore c = v->rosso ? T.errore : T.testo; if (v->spento) c = velo(c, 0.4);
    if (s && f->prova && f->menu.scelto != i) f->menu.scelto = -1;
    if (s || f->menu.scelto == i) riemp(f, q, 8, velo(T.testo, 0.08));
    if (v->icona) icona(f, v->icona, x + 15, y + 9, 16, v->rosso ? c : velo(T.tenue, v->spento ? 0.4 : 1));
    scrivi_in(f, SANS, 13.5, (Rett){x + 42, y, l - 52, 34}, SINISTRA, c, v->nome);
    if (v->scorciatoia) scrivi_in(f, MONO, 11, (Rett){x, y, l - 16, 34}, DESTRA, velo(T.tenue, v->spento ? 0.4 : 0.8), v->scorciatoia);
    if (!v->spento && cliccato(f, q)) fatto = v->id;
    y += 34;
  }
  if (fatto >= 0) { f->menu.aperto = false; f->sporca = true; f->su = f->giu = false; f->menu.fatto(f, fatto); }
}
void dialogo_apri(Fin *f, const char *titolo, const char *testo, const char *iniziale, const char *t1, const char *t2, const char *t3, int rosso, void (*fatto)(Fin *, int, const char *)) {
  const char *t[3] = {t1, t2, t3}; f->dialogo.n = 0; f->dialogo.aperto = true; f->dialogo.rosso = rosso; f->dialogo.fatto = fatto;
  snprintf(f->dialogo.titolo, sizeof f->dialogo.titolo, "%s", titolo); snprintf(f->dialogo.testo, sizeof f->dialogo.testo, "%s", testo ? testo : "");
  for (int i = 0; i < 3 && t[i]; i++) snprintf(f->dialogo.tasti[f->dialogo.n++], 40, "%s", t[i]);
  f->dialogo.con_campo = iniziale != NULL;
  if (iniziale) { campo_metti(&f->dialogo.campo, iniziale); const char *p = strrchr(iniziale, '.'); f->dialogo.campo.cur = p && p != iniziale ? p - iniziale : (int)strlen(iniziale); f->fuoco = &f->dialogo.campo; }
  f->sporca = true;
}
// La finestrella al centro: il primo tasto e' quello principale (a destra), Esc vale come l'ultimo.
static void dialogo_giro(Fin *f) {
  double l = fmin(440, f->l - 24); bool pr = f->prova; double at = 0;
  f->prova = true; if (f->dialogo.testo[0]) at = paragrafo(f, SANS, 14, (Rett){0, 0, l - 44, 0}, 21, T.tenue, f->dialogo.testo); f->prova = pr;
  double a = 22 + 26 + (at ? at + 8 : 4) + (f->dialogo.con_campo ? 52 : 0) + 58, x = round((f->l - l) / 2), y = fmax(8, round((f->a - a) / 2)); int fatto = -1;
  if (!pr) {
    riemp(f, (Rett){0, 0, f->l, f->a}, f->tipo == FLUTTUA ? 14 : 0, velo(esa(0), T.chiaro ? 0.25 : 0.5));
    riemp(f, (Rett){x, y, l, a}, 14, T.superficie); contorno(f, (Rett){x, y, l, a}, 14, mescola(T.testo, T.bordo, 0.1), 1);
    scrivi_in(f, FORTE, 16.5, (Rett){x + 22, y + 18, l - 44, 26}, SINISTRA, T.testo, f->dialogo.titolo);
    paragrafo(f, SANS, 14, (Rett){x + 22, y + 50, l - 44, 0}, 21, T.tenue, f->dialogo.testo);
  }
  if (f->dialogo.con_campo) { campo(f, (Rett){x + 22, y + 48 + (at ? at + 8 : 4), l - 44, 38}, &f->dialogo.campo, "", NULL); if (pr) f->fuoco = &f->dialogo.campo; }
  double tx = x + l - 22;
  for (int i = 0; i < f->dialogo.n; i++) {
    double w = largo(FORTE, 13.5, f->dialogo.tasti[i], -1) + 30; tx -= w;
    if (tasto(f, (Rett){tx, y + a - 52, w, 34}, NULL, f->dialogo.tasti[i], i == 0 ? (f->dialogo.rosso ? ROSSO : PIENO) : CONTORNO)) fatto = i;
    tx -= 8;
  }
  if (pr && f->tasto == XK_Escape) fatto = f->dialogo.n - 1;
  if (pr && (f->tasto == XK_Return || f->tasto == XK_KP_Enter)) fatto = 0;
  if (pr) { f->tasto = 0; f->testo[0] = 0; }
  if (fatto >= 0) { char t[1024]; snprintf(t, sizeof t, "%s", f->dialogo.campo.t); f->dialogo.aperto = false; f->fuoco = NULL; f->su = f->giu = false; f->sporca = true; if (f->dialogo.fatto) f->dialogo.fatto(f, fatto, t); }
}
static void sporca_dopo(void *d) { Fin *f = d; for (int i = 0; i < n_fin; i++) if (finestre[i] == f && f->avviso[0] && nx_ora() > f->avviso_fine) { f->avviso[0] = 0; f->sporca = true; } }
void avvisa(Fin *f, const char *fmt, ...) { va_list a; va_start(a, fmt); vsnprintf(f->avviso, sizeof f->avviso, fmt, a); va_end(a); f->avviso_fine = nx_ora() + 4200; f->sporca = true; }

// ---------------------------------------------------------------- finestre
// Prepara la memoria dove si disegna e quella condivisa con lo schermo (XShm: niente copie sul filo).
static void fin_memoria(Fin *f) {
  if (f->c) { cairo_destroy(f->c); cairo_surface_destroy(f->sup); XShmDetach(dpy, &f->shm); XSync(dpy, False); XDestroyImage(f->img); shmdt(f->shm.shmaddr); }
  f->sup = cairo_image_surface_create(f->argb ? CAIRO_FORMAT_ARGB32 : CAIRO_FORMAT_RGB24, f->pl, f->pa); f->c = cairo_create(f->sup); cairo_scale(f->c, nx_scala, nx_scala); f->l = ceil(f->pl / nx_scala - 0.01); f->a = ceil(f->pa / nx_scala - 0.01);
  cairo_font_options_t *o = cairo_font_options_create(); cairo_font_options_set_antialias(o, CAIRO_ANTIALIAS_GRAY);
  cairo_font_options_set_hint_style(o, CAIRO_HINT_STYLE_NONE); cairo_font_options_set_hint_metrics(o, CAIRO_HINT_METRICS_OFF); cairo_set_font_options(f->c, o); cairo_font_options_destroy(o);
  XVisualInfo vi; Visual *v = DefaultVisual(dpy, schermo); int prof = DefaultDepth(dpy, schermo);
  if (f->argb && XMatchVisualInfo(dpy, schermo, 32, TrueColor, &vi)) { v = vi.visual; prof = 32; }
  f->img = XShmCreateImage(dpy, v, prof, ZPixmap, NULL, &f->shm, f->pl, f->pa);
  f->shm.shmid = shmget(IPC_PRIVATE, f->img->bytes_per_line * f->pa, IPC_CREAT | 0600); f->shm.shmaddr = f->img->data = shmat(f->shm.shmid, NULL, 0);
  f->shm.readOnly = False; XShmAttach(dpy, &f->shm); XSync(dpy, False); shmctl(f->shm.shmid, IPC_RMID, NULL);   // sparisce da sola quando il programma finisce
  memset(f->img->data, 0, f->img->bytes_per_line * f->pa); f->intera = f->sporca = true;
}
Fin *fin_nuova(const char *titolo, const char *classe, int l, int a, int tipo, void (*disegna)(Fin *), void *dati) {
  Fin *f = calloc(1, sizeof *f); f->l = l; f->a = a; f->pl = l = px(l); f->pa = a = px(a); f->tipo = tipo; f->disegna = disegna; f->dati = dati; f->cursore_prima = -1;
  XSetWindowAttributes w = {0}; XVisualInfo vi; Visual *v = DefaultVisual(dpy, schermo); int prof = DefaultDepth(dpy, schermo);
  unsigned long m = CWBackPixmap | CWBorderPixel | CWColormap | CWBitGravity | CWEventMask; w.background_pixmap = None; w.border_pixel = 0; w.colormap = DefaultColormap(dpy, schermo); w.bit_gravity = NorthWestGravity;
  w.event_mask = ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask | EnterWindowMask | FocusChangeMask;
  if (tipo != NORMALE) { w.override_redirect = True; m |= CWOverrideRedirect; }
  f->argb = (tipo == FLUTTUA || tipo == NORMALE || tipo == TITOLO_VETRO) && XMatchVisualInfo(dpy, schermo, 32, TrueColor, &vi);
  if (f->argb) { v = vi.visual; prof = 32; w.colormap = XCreateColormap(dpy, radice, v, AllocNone); }
  f->x = XCreateWindow(dpy, radice, 0, 0, l, a, 0, prof, InputOutput, v, m, &w); f->gc = XCreateGC(dpy, f->x, 0, NULL);
  XClassHint ch = {(char *)classe, (char *)"Nexus"}; XSetClassHint(dpy, f->x, &ch); XSetWMProtocols(dpy, f->x, &A_CHIUDI, 1);
  XSizeHints sh = {.flags = PMinSize, .min_width = px(360) < l ? px(360) : l, .min_height = px(240) < a ? px(240) : a}; XSetWMNormalHints(dpy, f->x, &sh);
  fin_titolo(f, titolo); fin_memoria(f);
  for (int i = 0; i < 128; i++) if (i == n_fin) { finestre[n_fin] = f; ic[n_fin] = im ? XCreateIC(im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, f->x, XNFocusWindow, f->x, NULL) : NULL; n_fin++; break; }
  return f;
}
void fin_titolo(Fin *f, const char *t) { if (!strcmp(f->titolo, t)) return; snprintf(f->titolo, sizeof f->titolo, "%s", t); XChangeProperty(dpy, f->x, A_NOME, A_UTF8, 8, PropModeReplace, (unsigned char *)f->titolo, strlen(f->titolo)); }
void fin_mostra(Fin *f, bool si) { if (f->visibile == si) { if (si) XRaiseWindow(dpy, f->x); return; } f->visibile = si; if (si) { f->intera = true; fin_disegna_ora(f); XMapRaised(dpy, f->x); } else { XUnmapWindow(dpy, f->x); f->dentro = f->premuto = false; f->menu.aperto = f->dialogo.aperto = false; } }
void fin_sposta(Fin *f, int x, int y, int l, int a) { XMoveResizeWindow(dpy, f->x, x, y, l, a); if (l != f->pl || a != f->pa) { f->pl = l; f->pa = a; fin_memoria(f); } }
void fin_elimina(Fin *f) { f->morta = true; }
static void fin_libera(int i) {
  Fin *f = finestre[i]; if (ic[i]) XDestroyIC(ic[i]);
  cairo_destroy(f->c); cairo_surface_destroy(f->sup); XShmDetach(dpy, &f->shm); XSync(dpy, False); XDestroyImage(f->img); shmdt(f->shm.shmaddr); XFreeGC(dpy, f->gc); XDestroyWindow(dpy, f->x); free(f);
  n_fin--; finestre[i] = finestre[n_fin]; ic[i] = ic[n_fin];
}
// Un giro della finestra: il contenuto, poi quello che sta sopra (menu, finestrella, avviso).
static void giro(Fin *f) {
  f->sopra_attivo = f->menu.aperto || f->dialogo.aperto; f->in_sopra = false; bool m = f->menu.aperto, d = f->dialogo.aperto;
  if (f->prova && f->sopra_attivo) { f->in_sopra = true; if (m) menu_giro(f); else if (d) dialogo_giro(f); f->in_sopra = false; f->rotella = 0; f->su = f->giu = f->giu_destro = false; f->tasto = 0; f->testo[0] = 0; if (!f->morta) f->disegna(f); return; }
  f->disegna(f);
  if (f->prova) return;
  f->in_sopra = true; if (f->dialogo.aperto) dialogo_giro(f); if (f->menu.aperto) menu_giro(f); f->in_sopra = false;
  if (f->avviso[0]) { double w = fmin(f->l - 24, largo(SANS, 13.5, f->avviso, -1) + 36); Rett r = {round((f->l - w) / 2), f->a - 58 - f->margine, w, 38}; riemp(f, r, 19, T.tasto); scrivi_in(f, MEDIO, 13.5, (Rett){r.x + 16, r.y, w - 32, 38}, CENTRO, T.tasto_testo, f->avviso); }
}
// Mostra solo il pezzo che e' cambiato davvero: si confronta con quello gia' sullo schermo. E' il risparmio piu' grande su un PC lento.
// (la memcmp di musl confronta un byte alla volta: sul desktop intero si sentiva)
static bool uguali(const void *a, const void *b, size_t n) { const uint32_t *p = a, *q = b; n /= 4; size_t i = 0; for (; i + 8 <= n; i += 8) if ((p[i] ^ q[i]) | (p[i + 1] ^ q[i + 1]) | (p[i + 2] ^ q[i + 2]) | (p[i + 3] ^ q[i + 3]) | (p[i + 4] ^ q[i + 4]) | (p[i + 5] ^ q[i + 5]) | (p[i + 6] ^ q[i + 6]) | (p[i + 7] ^ q[i + 7])) return false; for (; i < n; i++) if (p[i] != q[i]) return false; return true; }
typedef struct { int x0, y0, x1, y1; } Pezzo;   // in pixel veri, estremi compresi
static bool presenta_pezzo(Fin *f, Pezzo p) {
  int st = cairo_image_surface_get_stride(f->sup), st2 = f->img->bytes_per_line, y0 = p.y0, y1 = p.y1, x0 = p.x1 + 1, x1 = p.x0 - 1; if (p.x1 < p.x0 || p.y1 < p.y0) return false;
  unsigned char *n = cairo_image_surface_get_data(f->sup), *v = (unsigned char *)f->img->data; size_t riga = (size_t)(p.x1 - p.x0 + 1) * 4, sx = (size_t)p.x0 * 4;
  if (f->intera) { x0 = p.x0; x1 = p.x1; }
  else {
    while (y0 <= y1 && uguali(n + (size_t)y0 * st + sx, v + (size_t)y0 * st2 + sx, riga)) y0++;
    if (y0 > y1) return false;
    while (y1 > y0 && uguali(n + (size_t)y1 * st + sx, v + (size_t)y1 * st2 + sx, riga)) y1--;
    for (int y = y0; y <= y1; y++) { uint32_t *a = (uint32_t *)(n + (size_t)y * st), *b = (uint32_t *)(v + (size_t)y * st2); int x = p.x0; while (x < x0 && a[x] == b[x]) x++; if (x < x0) x0 = x; x = p.x1; while (x > x1 && a[x] == b[x]) x--; if (x > x1) x1 = x; }
  }
  if (x1 < x0) return false;
  for (int y = y0; y <= y1; y++) memcpy(v + (size_t)y * st2 + x0 * 4, n + (size_t)y * st + x0 * 4, (x1 - x0 + 1) * 4);
  XShmPutImage(dpy, f->x, f->gc, f->img, x0, y0, x0, y0, x1 - x0 + 1, y1 - y0 + 1, False); return true;
}
// I pezzetti: muovendo il mouse cambia poco, e rifare tutta la finestra (sul desktop: tutto lo schermo) a ogni movimento la faceva andare a scatti.
void sporca_zona(Fin *f, Rett r) {
  if (r.l <= 0 || r.a <= 0) return; r = (Rett){r.x - 3, r.y - 3, r.l + 6, r.a + 6}; int max = sizeof f->zone / sizeof *f->zone;
  if (f->n_zone < max) { f->zone[f->n_zone++] = r; return; } Rett *u = &f->zone[max - 1]; double x = fmin(u->x, r.x), y = fmin(u->y, r.y); *u = (Rett){x, y, fmax(u->x + u->l, r.x + r.l) - x, fmax(u->y + u->a, r.y + r.a) - y};
}
static bool a_pezzi;   // si sta disegnando solo f->zone
bool da_rifare(Fin *f, Rett r) { if (!a_pezzi || f->prova) return true; for (int i = 0; i < f->n_zone; i++) { Rett *z = &f->zone[i]; if (r.x < z->x + z->l && r.x + r.l > z->x && r.y < z->y + z->a && r.y + r.a > z->y) return true; } return false; }
static void fin_disegna_tutta(Fin *f) { if (f->argb) { cairo_set_operator(f->c, CAIRO_OPERATOR_CLEAR); cairo_paint(f->c); cairo_set_operator(f->c, CAIRO_OPERATOR_OVER); } giro(f); cairo_surface_flush(f->sup); }
#ifdef VERIFICA   // solo per le prove: dopo un ridisegno a pezzi si rifa' tutto e si controlla che venga uguale; e si misurano i tempi
static void verifica(Fin *f, double ms) {
  static double sp, si, mp; static int n, male_; size_t t = (size_t)cairo_image_surface_get_stride(f->sup) * f->pa; unsigned char *c = malloc(t), *d; memcpy(c, cairo_image_surface_get_data(f->sup), t); double o = nx_ora(); a_pezzi = false; fin_disegna_tutta(f); d = cairo_image_surface_get_data(f->sup); o = nx_ora() - o; int x0 = 1 << 30, y0 = x0, x1 = -1, y1 = -1; int st = cairo_image_surface_get_stride(f->sup);
  for (size_t i = 0; i < t; i++) if (abs(c[i] - d[i]) > 3 && (f->argb || i % 4 != 3)) { int y = i / st, x = i % st / 4; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  sp += ms; si += o; mp = fmax(mp, ms); n++; if (x1 >= 0) {
    int mx = 0, quanti = 0; for (size_t i = 0; i < t; i++) { int q = abs(c[i] - d[i]); if (q > 3 && (f->argb || i % 4 != 3)) quanti++; if (q > mx && (f->argb || i % 4 != 3)) mx = q; } male_++; fprintf(stderr, "DIVERSO %s: %d,%d - %d,%d massimo %d in %d punti; zone", f->titolo, x0, y0, x1, y1, mx, quanti); for (int i = 0; i < f->n_zone; i++) fprintf(stderr, " [%.1f %.1f %.1f %.1f]", f->zone[i].x * nx_scala, f->zone[i].y * nx_scala, f->zone[i].l * nx_scala, f->zone[i].a * nx_scala); fprintf(stderr, " mouse %.1f %.1f\n", f->mx * nx_scala, f->my * nx_scala);
    if (mx > 24) { static int k; char q[60]; cairo_surface_t *z = cairo_image_surface_create_for_data(c, f->argb ? CAIRO_FORMAT_ARGB32 : CAIRO_FORMAT_RGB24, f->pl, f->pa, st); if (k < 6) { snprintf(q, sizeof q, "/tmp/v%d-pezzi.png", k); cairo_surface_write_to_png(z, q); snprintf(q, sizeof q, "/tmp/v%d-tutto.png", k++); cairo_surface_write_to_png(f->sup, q); } cairo_surface_destroy(z); }
  } if (n % 25 == 0) fprintf(stderr, "PEZZI %s: %d giri, diversi %d, a pezzi %.2f ms (massimo %.1f), intera %.2f ms\n", f->titolo, n, male_, sp / n, mp, si / n); free(c);
}
#endif
void fin_disegna_ora(Fin *f) {
  bool parte = !f->sporca && !f->intera && f->n_zone; f->sporca = false; f->prova = false; bool messo = false;
#ifdef VERIFICA
  double t0 = nx_ora();
#endif
  if (!parte) { fin_disegna_tutta(f); messo = presenta_pezzo(f, (Pezzo){0, 0, f->pl - 1, f->pa - 1}); }
#ifdef VERIFICA
  if (!parte) fprintf(stderr, "INTERA %s %dx%d %.1f ms\n", f->titolo, f->pl, f->pa, nx_ora() - t0);
#endif
  else {
    Pezzo p[sizeof f->zone / sizeof *f->zone]; cairo_save(f->c); cairo_matrix_t m; cairo_get_matrix(f->c, &m); cairo_identity_matrix(f->c); cairo_new_path(f->c); double o = nx_ora(); (void)o;
    for (int i = 0; i < f->n_zone; i++) { Rett r = f->zone[i]; p[i] = (Pezzo){(int)fmax(0, floor(r.x * nx_scala)), (int)fmax(0, floor(r.y * nx_scala)), (int)fmin(f->pl, ceil((r.x + r.l) * nx_scala)) - 1, (int)fmin(f->pa, ceil((r.y + r.a) * nx_scala)) - 1}; if (p[i].x1 >= p[i].x0 && p[i].y1 >= p[i].y0) cairo_rectangle(f->c, p[i].x0, p[i].y0, p[i].x1 - p[i].x0 + 1, p[i].y1 - p[i].y0 + 1); }
    cairo_clip(f->c); cairo_set_matrix(f->c, &m); a_pezzi = true; fin_disegna_tutta(f); a_pezzi = false; cairo_restore(f->c); for (int i = 0; i < f->n_zone; i++) messo |= presenta_pezzo(f, p[i]);
#ifdef VERIFICA
    XSync(dpy, False); verifica(f, nx_ora() - o);
#endif
  }
  f->n_zone = 0; f->intera = false; if (messo) XSync(dpy, False);   // si aspetta lo schermo: cosi' i disegni non si mettono in coda e il mouse non resta indietro
}

// ---------------------------------------------------------------- cursori disegnati da noi (freccia crema con il bordo scuro)
#include <X11/Xcursor/Xcursor.h>
static XcursorImage *cursore_figura(int tipo) {
  XcursorImage *im2 = XcursorImageCreate(32, 32); cairo_surface_t *s = cairo_image_surface_create_for_data((unsigned char *)im2->pixels, CAIRO_FORMAT_ARGB32, 32, 32, 128); cairo_t *c = cairo_create(s);
  cairo_set_operator(c, CAIRO_OPERATOR_CLEAR); cairo_paint(c); cairo_set_operator(c, CAIRO_OPERATOR_OVER); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
  im2->xhot = im2->yhot = 16;
  if (tipo == CUR_FRECCIA) { im2->xhot = im2->yhot = 3; static const double p[][2] = {{3, 3}, {3, 20.5}, {7.6, 16.4}, {10.6, 23}, {13.6, 21.7}, {10.7, 15.2}, {16.6, 14.8}}; for (int i = 0; i < 7; i++) cairo_line_to(c, p[i][0], p[i][1]); cairo_close_path(c); }
  else if (tipo == CUR_MANO) { im2->xhot = 11; im2->yhot = 4; cairo_translate(c, 4, 3); cairo_scale(c, 1, 1); svg_path(c, "M7 12V2.5a2 2 0 0 1 4 0V9h.5a1.8 1.8 0 0 1 3.4.6 1.8 1.8 0 0 1 3.1 1.2 1.6 1.6 0 0 1 2.6 1.4V16a7 7 0 0 1-7 7h-1.5a7 7 0 0 1-5.4-2.6L2.6 15.7a1.9 1.9 0 0 1 2.8-2.5z\""); }
  else if (tipo == CUR_TESTO) { cairo_move_to(c, 13, 7); cairo_line_to(c, 19, 7); cairo_move_to(c, 16, 7); cairo_line_to(c, 16, 25); cairo_move_to(c, 13, 25); cairo_line_to(c, 19, 25); cairo_set_source_rgb(c, 0.05, 0.05, 0.06); cairo_set_line_width(c, 4); cairo_stroke_preserve(c); cairo_set_source_rgb(c, 1, 1, 1); cairo_set_line_width(c, 1.6); cairo_stroke(c); }
  else { static const double ang[] = {0, 0, 0, 0, 90, 45, -45}; cairo_translate(c, 16, 16); cairo_rotate(c, ang[tipo] * M_PI / 180); static const double p[][2] = {{-11, 0}, {-6, -5}, {-6, -1.6}, {6, -1.6}, {6, -5}, {11, 0}, {6, 5}, {6, 1.6}, {-6, 1.6}, {-6, 5}}; for (int i = 0; i < 10; i++) cairo_line_to(c, p[i][0], p[i][1]); cairo_close_path(c); }
  if (tipo != CUR_TESTO) { cairo_set_source_rgb(c, 0.05, 0.05, 0.06); cairo_set_line_width(c, 1.7); cairo_stroke_preserve(c); cairo_set_source_rgb(c, 1, 1, 1); cairo_fill(c); }
  cairo_destroy(c); cairo_surface_flush(s); cairo_surface_destroy(s); return im2;
}
Cursor nx_cursore(int tipo) { static Cursor fatti[N_CURSORI]; if (!fatti[tipo]) { XcursorImage *i = cursore_figura(tipo); fatti[tipo] = XcursorImageLoadCursor(dpy, i); XcursorImageDestroy(i); } return fatti[tipo]; }
// Scrive i nostri cursori come tema, cosi' li usa anche Firefox: `nexus cursori <cartella>` (lo lancia strumenti/3-sistema.sh).
int cursori(const char *dir) {
  static const struct { int t; const char *nomi; } N[] = {{CUR_FRECCIA, "default left_ptr arrow top_left_arrow progress wait watch left_ptr_watch help context-menu not-allowed no-drop copy alias dnd-none dnd-copy dnd-move move all-scroll fleur crosshair cross cell"}, {CUR_MANO, "pointer hand1 hand2 hand grab grabbing openhand closedhand"}, {CUR_TESTO, "text xterm ibeam vertical-text"}, {CUR_ORIZZ, "ew-resize e-resize w-resize col-resize sb_h_double_arrow left_side right_side split_h h_double_arrow"}, {CUR_VERT, "ns-resize n-resize s-resize row-resize sb_v_double_arrow top_side bottom_side split_v v_double_arrow"}, {CUR_DIAG1, "nwse-resize nw-resize se-resize top_left_corner bottom_right_corner size_fdiag"}, {CUR_DIAG2, "nesw-resize ne-resize sw-resize top_right_corner bottom_left_corner size_bdiag"}};
  for (size_t i = 0; i < sizeof N / sizeof *N; i++) { XcursorImage *im2 = cursore_figura(N[i].t); XcursorImages *v = XcursorImagesCreate(1); v->nimage = 1; v->images[0] = im2; im2->size = 24; char b[600], p[900], *sv = NULL; snprintf(b, sizeof b, "%s", N[i].nomi); for (char *n = strtok_r(b, " ", &sv); n; n = strtok_r(NULL, " ", &sv)) { snprintf(p, sizeof p, "%s/%s", dir, n); if (!XcursorFilenameSaveImages(p, v)) return 1; } XcursorImagesDestroy(v); }
  return 0;
}

// ---------------------------------------------------------------- programmi e appunti
void nx_esegui(const char *const *arg) { pid_t p = fork(); if (p == 0) { if (fork() == 0) { setsid(); for (int i = 3; i < 256; i++) close(i); signal(SIGPIPE, SIG_DFL); execvp(arg[0], (char *const *)arg); _exit(127); } _exit(0); } if (p > 0) waitpid(p, NULL, 0); }
void nx_nexus(const char *prog, const char *file) { char io[512]; ssize_t n = readlink("/proc/self/exe", io, sizeof io - 1); if (n < 0) return; io[n] = 0; const char *a[] = {io, prog, file, NULL}; nx_esegui(a); }
bool nx_firefox(const char *ind) {
  static int va = -1; if (va < 0) { char r[4096]; FILE *g = fopen("/proc/cpuinfo", "r"); va = 0; while (g && fgets(r, sizeof r, g)) if (!strncmp(r, "flags", 5)) { va = strstr(r, " sse2") != NULL; break; } if (g) fclose(g); }
  if (!va || access("/usr/share/nexus/firefox", X_OK)) return false; const char *a[] = {"/usr/share/nexus/firefox", ind, NULL}; nx_esegui(a); return true;
}
int nx_installato(char parte[40], char vecchia[40], char nuova[40]) {
  char a[120] = "", b[80] = ""; FILE *g = fopen("/run/nexus/dischi-nexus", "r"); if (g) { if (!fgets(a, sizeof a, g)) a[0] = 0; fclose(g); } if ((g = fopen("/run/nexus/mezzo/nexus/versione", "r"))) { if (!fgets(b, sizeof b, g)) b[0] = 0; fclose(g); }
  char *v = strchr(a, '|'); if (!v || !b[0]) return 0; *v++ = 0; v[strcspn(v, "\n")] = 0; b[strcspn(b, "\n")] = 0; const char *da = strchr(v, '-'), *db = strchr(b, '-'); if (!da || !db) return 0;   // versione-dataora: conta la data
  snprintf(parte, 40, "%s", a); snprintf(vecchia, 40, "%.*s", (int)(da - v), v); snprintf(nuova, 40, "%.*s", (int)(db - b), b); return strcmp(da, db) < 0 ? 1 : 2;
}
void nx_resta(void) { XChangeProperty(dpy, radice, XInternAtom(dpy, "_NEXUS_RESTA", False), XA_STRING, 8, PropModeReplace, (unsigned char *)"1", 1); XFlush(dpy); }
void appunti_metti(const char *t, size_t n) { char p[64]; snprintf(p, sizeof p, APPUNTI ".%d", getpid()); int d = open(p, O_CREAT | O_WRONLY | O_TRUNC | O_NOFOLLOW, 0600); if (d < 0) return; bool ok = write(d, t, n) == (ssize_t)n; close(d); if (ok) rename(p, APPUNTI); else unlink(p); }
char *appunti_leggi(void) { int d = open(APPUNTI, O_RDONLY | O_NOFOLLOW); struct stat s; if (d < 0) return NULL; char *b = NULL; if (!fstat(d, &s) && s.st_size < 64 << 20 && (b = malloc(s.st_size + 1))) { ssize_t n = read(d, b, s.st_size); if (n <= 0) { free(b); b = NULL; } else b[n] = 0; } close(d); return b; }

// ---------------------------------------------------------------- avvio e giro degli eventi
static struct { int fd; void (*fa)(void *); void *dati; } fdi[16]; static int n_fd;
static struct { int ms; double poi; void (*fa)(void *); void *dati; bool vivo; } orologi[32];
void nx_fd(int fd, void (*fa)(void *), void *d) { for (int i = 0; i < n_fd; i++) if (fdi[i].fd == fd) { if (!fa) fdi[i] = fdi[--n_fd]; else { fdi[i].fa = fa; fdi[i].dati = d; } return; } if (fa && n_fd < 16) { fdi[n_fd].fd = fd; fdi[n_fd].fa = fa; fdi[n_fd++].dati = d; } }
int nx_ogni(int ms, void (*fa)(void *), void *d) { for (int i = 0; i < 32; i++) if (!orologi[i].vivo) { orologi[i].ms = ms; orologi[i].poi = nx_ora() + ms; orologi[i].fa = fa; orologi[i].dati = d; orologi[i].vivo = true; return i; } return -1; }
void nx_ferma(int i) { if (i >= 0 && i < 32) orologi[i].vivo = false; }
static int errore_x(Display *d, XErrorEvent *e) { if (getenv("NEXUS_DEBUG")) { char b[128]; XGetErrorText(d, e->error_code, b, sizeof b); fprintf(stderr, "X: %s (%d.%d)\n", b, e->request_code, e->minor_code); } return 0; }  // finestre chiuse mentre le guardavamo: normale
bool nx_apri(void) {
  setlocale(LC_CTYPE, ""); XSetLocaleModifiers(""); signal(SIGPIPE, SIG_IGN);
  if (!(dpy = XOpenDisplay(NULL))) { fprintf(stderr, "nexus: lo schermo non risponde\n"); return false; }
  schermo = DefaultScreen(dpy); radice = RootWindow(dpy, schermo); XSetErrorHandler(errore_x);
  A_CHIUDI = XInternAtom(dpy, "WM_DELETE_WINDOW", False); A_PROTOCOLLI = XInternAtom(dpy, "WM_PROTOCOLS", False); A_NOME = XInternAtom(dpy, "_NET_WM_NAME", False);
  A_UTF8 = XInternAtom(dpy, "UTF8_STRING", False); A_ASPETTO = XInternAtom(dpy, "_NEXUS_ASPETTO", False);
  im = XOpenIM(dpy, NULL, NULL, NULL); XSelectInput(dpy, radice, PropertyChangeMask);
  static const char *file[] = {"sans.ttf", "medio.ttf", "forte.ttf", "mono.ttf", "titoli.ttf", "serif.ttf", "riserva.ttf"};
  if (FT_Init_FreeType(&ftl)) return false;
  for (int i = 0; i <= N_CARATTERI; i++) if (!carica_carattere(i, file[i])) return false;
  tema_carica(); return true;
}
static void prova(Fin *f) {
  f->prova = true; f->caldo = (Rett){0}; f->cursore = CUR_FRECCIA; giro(f); f->prova = false;
  if (memcmp(&f->caldo, &f->caldo_prima, sizeof(Rett))) { if (f->pezzi && !f->sopra_attivo) { sporca_zona(f, f->caldo_prima); sporca_zona(f, f->caldo); } else f->sporca = true; f->caldo_prima = f->caldo; }
  if (f->cursore != f->cursore_prima) { f->cursore_prima = f->cursore; XDefineCursor(dpy, f->x, nx_cursore(f->cursore)); }
}
static void (*unico_pagina)(int);
static void evento(XEvent *e) {
  if (e->type == MappingNotify) { XRefreshKeyboardMapping(&e->xmapping); return; }
  if (e->type == PropertyNotify && e->xproperty.window == radice && e->xproperty.atom == A_ASPETTO) { double prima_ = nx_scala; tema_carica(); for (int i = 0; i < n_fin; i++) { if (nx_scala != prima_) fin_memoria(finestre[i]); finestre[i]->sporca = true; } if (nx_tema_cambiato) nx_tema_cambiato(); }
  int k = -1; for (int i = 0; i < n_fin; i++) if (finestre[i]->x == e->xany.window) k = i;
  if (k < 0) return;
  Fin *f = finestre[k]; if (f->morta) return;
  f->giu = f->su = f->giu_destro = f->doppio = false; f->tasto = 0; f->testo[0] = 0; f->rotella = 0;
  switch (e->type) {
    case Expose: f->intera = f->sporca = true; return;
    case ConfigureNotify: if (e->xconfigure.width != f->pl || e->xconfigure.height != f->pa) { f->pl = e->xconfigure.width; f->pa = e->xconfigure.height; fin_memoria(f); } return;
    case MotionNotify: while (XCheckTypedWindowEvent(dpy, f->x, MotionNotify, e)) {} f->mx = e->xmotion.x / nx_scala; f->my = e->xmotion.y / nx_scala; f->mod = e->xmotion.state; f->dentro = true; break;
    case EnterNotify: f->mx = e->xcrossing.x / nx_scala; f->my = e->xcrossing.y / nx_scala; f->dentro = true; break;
    case LeaveNotify: if (e->xcrossing.mode != NotifyNormal || f->premuto) return; f->dentro = false; break;
    case ButtonPress: f->mx = e->xbutton.x / nx_scala; f->my = e->xbutton.y / nx_scala; f->mod = e->xbutton.state; f->dentro = true; f->sporca = true;
      if (e->xbutton.button == 1) { f->giu = f->premuto = true; f->px = f->mx; f->py = f->my; double o = e->xbutton.time; f->doppio = o - f->ultimo_clic < 420 && hypot(f->mx - f->ucx, f->my - f->ucy) < 6; f->ultimo_clic = f->doppio ? 0 : o; f->ucx = f->mx; f->ucy = f->my; }
      else if (e->xbutton.button == 3) f->giu_destro = true; else if (e->xbutton.button == 4) f->rotella = -1; else if (e->xbutton.button == 5) f->rotella = 1;
      break;
    case ButtonRelease: if (e->xbutton.button != 1) return; f->mx = e->xbutton.x / nx_scala; f->my = e->xbutton.y / nx_scala; f->mod = e->xbutton.state; f->su = true; f->sporca = true; prova(f); if (f->morta) return; f->su = false; f->premuto = false; break;
    case KeyPress: { Status s; KeySym q = 0; int n; if (ic[k]) n = Xutf8LookupString(ic[k], &e->xkey, f->testo, sizeof f->testo - 1, &q, &s); else n = XLookupString(&e->xkey, f->testo, sizeof f->testo - 1, &q, NULL); f->testo[n > 0 ? n : 0] = 0; f->tasto = q ? q : (n > 0 ? XK_VoidSymbol : 0); f->mod = e->xkey.state; if (!f->tasto) return; f->sporca = true; break; }
    case FocusIn: if (ic[k]) XSetICFocus(ic[k]); return;
    case ClientMessage: if (e->xclient.message_type == XInternAtom(dpy, "_NEXUS_PAGINA", False)) { if (unico_pagina) { unico_pagina(e->xclient.data.l[0]); f->sporca = true; } return; } if (e->xclient.message_type == A_PROTOCOLLI && (Atom)e->xclient.data.l[0] == A_CHIUDI && (!f->chiudi || f->chiudi(f))) f->morta = true; return;
    default: return;
  }
  prova(f);
}
static Atom unico_atomo(const char *n) { char t[60]; snprintf(t, sizeof t, "_NEXUS_UNICO_%s", n); return XInternAtom(dpy, t, False); }
static void (*unico_pagina)(int);
bool nx_unico(const char *n, int k) {
  Window w = XGetSelectionOwner(dpy, unico_atomo(n)); if (!w) return false; XEvent e = {.xclient = {.type = ClientMessage, .window = w, .message_type = XInternAtom(dpy, "_NEXUS_PAGINA", False), .format = 32, .data.l = {k}}}; if (k >= 0) XSendEvent(dpy, w, False, NoEventMask, &e);
  e.xclient.message_type = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False); XSendEvent(dpy, radice, False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XSync(dpy, False); return true;
}
void nx_unico_sono(Fin *f, const char *n, void (*pagina)(int)) { unico_pagina = pagina; XSetSelectionOwner(dpy, unico_atomo(n), f->x, CurrentTime); }
void nx_ciclo(void) {
  double avvisi = 0;
  while (!nx_fine) {
    while (XPending(dpy)) { XEvent e; XNextEvent(dpy, &e); if (e.type != MappingNotify && XFilterEvent(&e, None)) continue; if (nx_evento && nx_evento(&e)) continue; evento(&e); }
    double ora = nx_ora();
    for (int i = 0; i < 32; i++) if (orologi[i].vivo && ora >= orologi[i].poi) { orologi[i].poi = ora + orologi[i].ms; orologi[i].fa(orologi[i].dati); }
    if (ora > avvisi) { avvisi = ora + 400; for (int i = 0; i < n_fin; i++) sporca_dopo(finestre[i]); }
    for (int i = 0; i < n_fin; i++) if (finestre[i]->morta) { fin_libera(i); i--; }
    if (!n_fin) return;
    for (int i = 0; i < n_fin; i++) if ((finestre[i]->sporca || finestre[i]->n_zone) && finestre[i]->visibile) fin_disegna_ora(finestre[i]);
    if (nx_dopo) nx_dopo();
    XFlush(dpy); if (XPending(dpy)) continue;
    double att = 60000; for (int i = 0; i < 32; i++) if (orologi[i].vivo) att = fmin(att, orologi[i].poi - nx_ora());
    struct pollfd p[17]; int nf = n_fd; p[0] = (struct pollfd){ConnectionNumber(dpy), POLLIN, 0}; for (int i = 0; i < nf; i++) p[i + 1] = (struct pollfd){fdi[i].fd, POLLIN, 0};
    if (poll(p, nf + 1, att < 0 ? 0 : (int)ceil(att)) > 0) { if (p[0].revents & (POLLERR | POLLHUP)) return; for (int i = 0; i < nf; i++) if (p[i + 1].revents) for (int k = 0; k < n_fd; k++) if (fdi[k].fd == p[i + 1].fd) { fdi[k].fa(fdi[k].dati); break; } }
  }
}
