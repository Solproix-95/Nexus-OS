#define _GNU_SOURCE
#include "testo.h"
#include <strings.h>

static size_t minore(Testo *t) { return t->cur < t->sel ? t->cur : t->sel; }
static size_t maggiore(Testo *t) { return t->cur < t->sel ? t->sel : t->cur; }
static void passo_libera(Passo *p) { free(p->tolto); free(p->messo); }
void testo_metti(Testo *t, char *b, size_t n) { free(t->b); for (int i = 0; i < t->np; i++) passo_libera(&t->passi[i]); t->np = t->ora = 0; t->b = b; t->n = n; t->cap = n + 1; t->cur = t->sel = 0; t->s.y = 0; t->da_rifare = true; t->versione = 0; t->vuole_x = -1; }

static bool cambia(Testo *t, size_t da, size_t togli, const char *s, size_t n) {
  if (t->n - togli + n + 1 > t->cap) { size_t c = (t->n - togli + n) * 3 / 2 + 256; char *q = realloc(t->b, c); if (!q) return false; t->b = q; t->cap = c; }
  memmove(t->b + da + n, t->b + da + togli, t->n - da - togli); memcpy(t->b + da, s, n); t->n = t->n - togli + n; t->b[t->n] = 0; t->da_rifare = t->segui = true; t->versione++; t->vuole_x = -1; return true;
}
// Ogni modifica passa da qui: cosi' si puo' annullare. Le lettere scritte di seguito valgono come un passo solo.
void testo_sostituisci(Testo *t, size_t da, size_t a, const char *s, size_t n) {
  if (da == a && !n) return;
  Passo p = {da, a - da, n, memcpy(malloc(a - da + 1), t->b + da, a - da), memcpy(malloc(n + 1), s, n)}; if (!cambia(t, da, a - da, s, n)) { passo_libera(&p); return; }
  t->cur = t->sel = da + n; while (t->np > t->ora) passo_libera(&t->passi[--t->np]);
  Passo *u = t->np ? &t->passi[t->np - 1] : NULL;
  if (u && t->attacca && !p.ntolto && !u->ntolto && u->pos + u->nmesso == da && n < 8 && *s != '\n' && !(*s == ' ' && u->messo[u->nmesso - 1] != ' ')) { u->messo = realloc(u->messo, u->nmesso + n + 1); memcpy(u->messo + u->nmesso, s, n); u->nmesso += n; passo_libera(&p); }
  else { if (t->np == t->cap_p) { t->cap_p = t->cap_p ? t->cap_p * 2 : 64; t->passi = realloc(t->passi, t->cap_p * sizeof *t->passi); } t->passi[t->np++] = p; t->ora = t->np; }
  t->attacca = true;
}
bool testo_annulla(Testo *t) { if (!t->ora) return false; Passo *p = &t->passi[--t->ora]; cambia(t, p->pos, p->nmesso, p->tolto, p->ntolto); t->sel = p->pos; t->cur = p->pos + p->ntolto; t->attacca = false; return true; }
bool testo_ripeti(Testo *t) { if (t->ora >= t->np) return false; Passo *p = &t->passi[t->ora++]; cambia(t, p->pos, p->ntolto, p->messo, p->nmesso); t->cur = t->sel = p->pos + p->nmesso; t->attacca = false; return true; }
void testo_copia(Testo *t, bool taglia) { size_t a = minore(t), b = maggiore(t); if (a == b) return; appunti_metti(t->b + a, b - a); if (taglia) { t->attacca = false; testo_sostituisci(t, a, b, "", 0); } }
void testo_incolla(Testo *t) { char *s = appunti_leggi(); if (!s) return; size_t n = 0; for (char *p = s; *p; p++) if (*p != '\r') s[n++] = *p; t->attacca = false; testo_sostituisci(t, minore(t), maggiore(t), s, n); t->attacca = false; free(s); }

static double alta(Testo *t) { return round(t->misura * 1.55); }
static double lettera(Testo *t, uint32_t c) { return c == '\t' ? largo_lettera(t->car, t->misura, ' ') * 4 : largo_lettera(t->car, t->misura, c); }
static void metti_riga(Testo *t, size_t p) { if (t->nr + 1 >= t->cap_r) { t->cap_r = t->cap_r ? t->cap_r * 2 : 256; t->riga = realloc(t->riga, t->cap_r * sizeof *t->riga); } t->riga[t->nr++] = p; }
// Divide il testo in righe larghe al massimo `l`, andando a capo fra le parole.
static void impagina(Testo *t, double l) {
  if (!t->da_rifare && t->larga_fatta == l && t->misura_fatta == t->misura && t->car_fatto == t->car) return;
  t->nr = 0; metti_riga(t, 0); double w = 0, dopo = 0; size_t sp = 0; const char *f = t->b + t->n; int k;
  for (size_t i = 0; i < t->n;) { uint32_t c = u8_leggi(t->b + i, f, &k); if (c == '\n') { metti_riga(t, i + 1); w = 0; sp = 0; i++; continue; } double q = lettera(t, c); if (w + q > l && i > t->riga[t->nr - 1] && c != ' ') { if (sp > t->riga[t->nr - 1]) { metti_riga(t, sp); w = w - dopo; } else { metti_riga(t, i); w = 0; } sp = 0; } w += q; i += k; if (c == ' ' || c == '\t' || c == '-') { sp = i; dopo = w; } }
  t->riga[t->nr] = t->n + 1; t->da_rifare = false; t->larga_fatta = l; t->misura_fatta = t->misura; t->car_fatto = t->car;
}
static int riga_di(Testo *t, size_t p) { int a = 0, b = t->nr - 1; while (a < b) { int m = (a + b + 1) / 2; if (t->riga[m] <= p) a = m; else b = m - 1; } return a; }
static size_t fine_riga(Testo *t, int r) { size_t e = r + 1 < t->nr ? t->riga[r + 1] : t->n; if (r + 1 < t->nr && e > t->riga[r]) { if (t->b[e - 1] == '\n') e--; else if (t->b[e - 1] == ' ') e--; } return e; }
static double x_di(Testo *t, int r, size_t p) { double w = 0; int k; for (size_t i = t->riga[r]; i < p && i < t->n; i += k) w += lettera(t, u8_leggi(t->b + i, t->b + t->n, &k)); return w; }
static size_t punto(Testo *t, int r, double x) { if (r < 0) return 0; if (r >= t->nr) return t->n; double w = 0; int k; size_t i = t->riga[r], e = fine_riga(t, r); for (; i < e; i += k) { double q = lettera(t, u8_leggi(t->b + i, t->b + t->n, &k)); if (w + q / 2 > x) break; w += q; } return i; }
static bool di_parola(char c) { return (unsigned char)c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static size_t parola(Testo *t, size_t p, int d) { if (d > 0) { while (p < t->n && !di_parola(t->b[p])) p++; while (p < t->n && di_parola(t->b[p])) p++; } else { while (p > 0 && !di_parola(t->b[p - 1])) p--; while (p > 0 && di_parola(t->b[p - 1])) p--; } return p; }
bool testo_trova(Testo *t, const char *s, bool av) {
  size_t n = strlen(s); if (!n || n > t->n) return false; size_t max = t->n - n + 1, i = av ? minore(t) + (maggiore(t) - minore(t) == n) : minore(t);
  for (size_t k = 0; k < max; k++) { if (av) { if (i >= max) i = 0; if (!strncasecmp(t->b + i, s, n)) break; i++; } else { i = i ? i - 1 : max - 1; if (i >= max) i = max - 1; if (!strncasecmp(t->b + i, s, n)) break; } }
  if (i >= max || strncasecmp(t->b + i, s, n)) return false;
  t->sel = i; t->cur = i + n; t->segui = true; t->vuole_x = -1; return true;
}
void testo_dove(Testo *t, int *riga, int *col, int *parole) {
  static size_t dc = -1, r0; static int c0, p0; static unsigned long vv = -1; static const Testo *tt;   // si ricalcola solo se e' cambiato qualcosa
  if (tt != t || vv != t->versione) { bool d = false; p0 = 0; for (size_t i = 0; i < t->n; i++) { bool q = !strchr(" \n\t\r", t->b[i]); if (q && !d) p0++; d = q; } dc = -1; }
  if (dc != t->cur) { r0 = 1; size_t in = 0; for (size_t i = 0; i < t->cur; i++) if (t->b[i] == '\n') { r0++; in = i + 1; } c0 = 1; for (size_t i = in; i < t->cur; i++) if ((t->b[i] & 0xC0) != 0x80) c0++; }
  tt = t; vv = t->versione; dc = t->cur; *riga = r0; *col = c0; *parole = p0;
}
static void muovi(Testo *t, size_t p, bool sh) { t->cur = p; if (!sh) t->sel = p; t->segui = true; t->attacca = false; }
static void tasti(Fin *f, Testo *t, Rett z) {
  KeySym k = f->tasto; if (!k || (f->sopra_attivo && !f->in_sopra)) return;
  bool sh = f->mod & ShiftMask, ct = f->mod & ControlMask, alt = f->mod & Mod1Mask; if (k >= XK_A && k <= XK_Z) k += 32;
  if (k == XK_Insert && ct) k = XK_c; else if (k == XK_Insert && sh) { ct = true; sh = false; k = XK_v; } else if (k == XK_Delete && sh && t->cur != t->sel) { ct = true; sh = false; k = XK_x; }   // le scorciatoie vecchie, ancora usate
  int r = riga_di(t, t->cur), pag = fmax(1, floor(z.a / alta(t)) - 1); bool scelto = t->cur != t->sel, fatto = true;
  int d = k == XK_Up ? -1 : k == XK_Down ? 1 : k == XK_Prior ? -pag : k == XK_Next ? pag : 0;
  if (d) { if (t->vuole_x < 0) t->vuole_x = x_di(t, r, t->cur); double x = t->vuole_x; int q = r + d; muovi(t, q < 0 ? 0 : q >= t->nr ? t->n : punto(t, q, x), sh); t->vuole_x = x; f->tasto = 0; f->testo[0] = 0; return; }
  if (k == XK_Left) muovi(t, scelto && !sh ? minore(t) : ct ? parola(t, t->cur, -1) : (size_t)u8_indietro(t->b, t->cur), sh); else if (k == XK_Right) muovi(t, scelto && !sh ? maggiore(t) : ct ? parola(t, t->cur, 1) : (size_t)u8_avanti(t->b, t->cur, t->n), sh);
  else if (k == XK_Home) muovi(t, ct ? 0 : t->riga[r], sh); else if (k == XK_End) muovi(t, ct ? t->n : fine_riga(t, r), sh);
  else if (k == XK_BackSpace) testo_sostituisci(t, scelto ? minore(t) : ct ? parola(t, t->cur, -1) : (size_t)u8_indietro(t->b, t->cur), maggiore(t), "", 0); else if (k == XK_Delete) testo_sostituisci(t, minore(t), scelto ? maggiore(t) : ct ? parola(t, t->cur, 1) : (size_t)u8_avanti(t->b, t->cur, t->n), "", 0);
  else if (k == XK_Return || k == XK_KP_Enter) testo_sostituisci(t, minore(t), maggiore(t), "\n", 1); else if (k == XK_Tab && !ct && !alt) testo_sostituisci(t, minore(t), maggiore(t), "\t", 1);
  else if (ct && k == XK_a) { t->sel = 0; t->cur = t->n; } else if (ct && k == XK_c) testo_copia(t, false); else if (ct && k == XK_x) testo_copia(t, true); else if (ct && k == XK_v) testo_incolla(t);
  else if (ct && (k == XK_y || (k == XK_z && sh))) testo_ripeti(t); else if (ct && k == XK_z) testo_annulla(t);
  else if (!ct && !alt && ((unsigned char)f->testo[0] >= 32 && f->testo[0] != 127)) testo_sostituisci(t, minore(t), maggiore(t), f->testo, strlen(f->testo)); else fatto = false;
  if (fatto) { f->tasto = 0; f->testo[0] = 0; t->vuole_x = -1; f->sporca = true; }
}
void testo_giro(Fin *f, Testo *t, Rett z) {
  double mar = 22, h = alta(t); if (!t->b) { t->b = calloc(1, 256); t->cap = 256; } if (!t->misura) t->misura = 15; impagina(t, z.l - 2 * mar - 6);
  if (f->prova) {
    scorrevole(f, z, &t->s, t->nr * h + 32); if (sopra(f, (Rett){z.x, z.y, z.l - 13, z.a})) f->cursore = CUR_TESTO;
    bool lib = !(f->sopra_attivo && !f->in_sopra), in = f->dentro && dentro((Rett){z.x, z.y, z.l - 13, z.a}, f->px, f->py);
    if (lib && in && !t->s.preso && (f->giu || (f->premuto && !f->su))) { size_t p = punto(t, floor((f->my - z.y - 16 + t->s.y) / h), f->mx - z.x - mar); if (f->giu) f->fuoco = NULL; if (f->doppio) { t->sel = parola(t, u8_avanti(t->b, p, t->n), -1); t->cur = parola(t, t->sel, 1); f->premuto = false; } else if (p != t->cur || f->giu) muovi(t, p, !f->giu || (f->mod & ShiftMask)); t->vuole_x = -1; f->sporca = true; }
    if (!f->fuoco) tasti(f, t, z);
  }
  if (t->da_rifare) impagina(t, z.l - 2 * mar - 6);
  if (t->segui) { double y = riga_di(t, t->cur) * h; t->s.max = fmax(0, t->nr * h + 32 - z.a); if (y < t->s.y) t->s.y = y; if (y + h + 32 > t->s.y + z.a) t->s.y = y + h + 32 - z.a; t->segui = false; }
  if (f->prova) return;
  scorrevole(f, z, &t->s, t->nr * h + 32); taglia(f, z); size_t a = minore(t), b = maggiore(t); int r0 = fmax(0, floor((t->s.y - 16) / h)), rc = riga_di(t, t->cur);
  for (int r = r0; r < t->nr; r++) {
    double y = z.y + 16 + r * h - t->s.y, x = z.x + mar; if (y > z.y + z.a) break; size_t i = t->riga[r], e = fine_riga(t, r), fin = t->riga[r + 1];
    if (b > i && a < fin && a != b) { double xa = a > i ? x_di(t, r, a) : 0, xb = x_di(t, r, b < e ? b : e) + (b > e ? 6 : 0); riemp(f, (Rett){x + xa, y, xb - xa, h}, 2, velo(T.iri[2], T.chiaro ? 0.28 : 0.32)); }
    while (i < e) { size_t k = i; while (k < e && t->b[k] != '\t' && t->b[k] != '\r') k++; if (k > i) x = scrivi(f, t->car, t->misura, x, round(y + h * 0.7), T.testo, t->b + i, k - i); if (k < e) { if (t->b[k] == '\t') x += lettera(t, '\t'); k++; } i = k; if (x > z.x + z.l + 50) break; }
    if (r == rc && !f->fuoco) riemp(f, (Rett){round(z.x + mar + x_di(t, r, t->cur)) - 0.7, y + 1, 1.6, h - 2}, 0, T.testo);
  }
  if (!t->n) scrivi(f, t->car, t->misura, z.x + mar + 4, round(z.y + 16 + h * 0.7), velo(T.tenue, 0.6), "Scrivi qui…", -1);
  ritaglio_fine(f);
}
