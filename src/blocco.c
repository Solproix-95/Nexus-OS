// Editor di testo: apre e salva i file .txt (e simili). Il foglio e' `testo`; qui ci sono file, salvataggio e tasti.
#define _GNU_SOURCE
#include "file.h"
#include "testo.h"
#include <sys/stat.h>
#include <unistd.h>
static Fin *f; static Testo t; static char dove[PATH_MAX]; static unsigned long salvata; static bool a_capo_windows, segno_utf8, chiudi_dopo, trova_aperto, era_latin; static Campo trova; static time_t quando;

static bool cambiato(void) { return t.versione != salvata; }
static void titolo(void) { const char *n = strrchr(dove, '/'); char b[300]; snprintf(b, sizeof b, "%s%s", cambiato() ? "• " : "", n ? n + 1 : "Senza nome"); fin_titolo(f, b); }
// I vecchi file di Windows non sono in UTF-8: le accentate si traducono (CP1252 vale quasi sempre come Latin-1).
static char *da_latin(const char *b, size_t n, size_t *m) {
  static const uint16_t alti[32] = {0x20AC, 0, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0, 0x17D, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0, 0x17E, 0x178};
  char *o = malloc(n * 3 + 1); size_t k = 0; for (size_t i = 0; i < n; i++) { unsigned c = (unsigned char)b[i]; if (c < 0x80) { o[k++] = c; continue; } if (c < 0xA0 && alti[c - 0x80]) c = alti[c - 0x80]; if (c < 0x800) { o[k++] = 0xC0 | c >> 6; o[k++] = 0x80 | (c & 63); } else { o[k++] = 0xE0 | c >> 12; o[k++] = 0x80 | (c >> 6 & 63); o[k++] = 0x80 | (c & 63); } } o[k] = 0; *m = k; return o;
}
static bool utf8_giusto(const char *b, size_t n) { int k; for (size_t i = 0; i < n; i += k) if (u8_leggi(b + i, b + n, &k) == 0xFFFD && k == 1) return false; return true; }
static const char *apri(const char *p) {
  size_t n; const char *e; char *b = leggi_tutto(p, 16 << 20, &n, &e); if (!b) return e; if (memchr(b, 0, n)) { free(b); return "Questo file non è un testo: aprendolo qui si rovinerebbe."; }
  if (n >= 3 && !memcmp(b, "\xEF\xBB\xBF", 3)) { segno_utf8 = true; n -= 3; memmove(b, b + 3, n + 1); } if (!utf8_giusto(b, n)) { size_t m; char *o = da_latin(b, n, &m); free(b); b = o; n = m; era_latin = true; }
  a_capo_windows = memmem(b, n, "\r\n", 2) != NULL; if (a_capo_windows) { size_t k = 0; for (size_t i = 0; i < n; i++) if (!(b[i] == '\r' && i + 1 < n && b[i + 1] == '\n')) b[k++] = b[i]; n = k; b[n] = 0; }   // gli a capo di Windows si rimettono al salvataggio
  testo_metti(&t, b, n); salvata = 0; struct stat s; if (!stat(p, &s)) quando = s.st_mtime; if (!realpath(p, dove)) snprintf(dove, sizeof dove, "%s", p); return NULL;
}
static void salva_come(void);
static void altrove(Fin *x, int k, const char *c) { if (k == 0) salva_come(); }
static void scrivi_file(void) {
  size_t n = t.n, k = 0; if (a_capo_windows) for (size_t i = 0; i < t.n; i++) n += t.b[i] == '\n'; char *b = malloc(n + 4); if (!b) { avvisa(f, "Non c'è abbastanza memoria: chiudi qualche programma"); return; }
  if (segno_utf8) { memcpy(b, "\xEF\xBB\xBF", 3); k = 3; } for (size_t i = 0; i < t.n; i++) { if (a_capo_windows && t.b[i] == '\n') b[k++] = '\r'; b[k++] = t.b[i]; }
  const char *e = scrivi_sicuro(dove, b, k); free(b); if (e) { chiudi_dopo = false; dialogo_apri(f, "Non sono riuscito a salvare", e, NULL, "Salva da un'altra parte", "Annulla", NULL, 0, altrove); return; }
  struct stat s; if (!stat(dove, &s)) quando = s.st_mtime; salvata = t.versione; titolo(); if (chiudi_dopo) { fin_elimina(f); return; } avvisa(f, "Salvato");
}
static void sovrascrivi(Fin *x, int k, const char *c) { if (k == 0) scrivi_file(); else if (k == 1) salva_come(); else { chiudi_dopo = false; nx_resta(); } }
static void salva(void) {
  if (!dove[0]) { salva_come(); return; } struct stat s; if (!stat(dove, &s) && s.st_mtime != quando) { dialogo_apri(f, "Il file è cambiato", "Un altro programma lo ha modificato mentre era aperto qui. Se salvi, resta la tua versione.", NULL, "Salva la mia", "Salva con un altro nome", "Annulla", 0, sovrascrivi); return; } scrivi_file();
}
static void nome_scelto(Fin *x, int k, const char *c) {
  if (k == 2) { chiudi_dopo = false; nx_resta(); return; } char d[600], nome[NAME_MAX + 1], libero[NAME_MAX + 1], base[300]; snprintf(base, sizeof base, "%.250s", c); if (!strchr(base, '.')) strcat(base, ".txt"); casa(k == 0 ? "Documenti" : "Scrivania", d, sizeof d); mkdir(d, 0755);
  const char *e = crea(d, base, false, libero, sizeof libero); if (e) { avvisa(f, "%s", e); chiudi_dopo = false; return; } snprintf(nome, sizeof nome, "%s", libero); snprintf(dove, sizeof dove, "%s/%s", d, nome); struct stat s; if (!stat(dove, &s)) quando = s.st_mtime; scrivi_file();
}
static void salva_come(void) { const char *n = strrchr(dove, '/'); dialogo_apri(f, "Che nome gli do?", "Scrivi un nome e scegli dove metterlo.", n ? n + 1 : "Senza nome.txt", "Nei Documenti", "Sulla Scrivania", "Annulla", 0, nome_scelto); }
static void prima_di_chiudere(Fin *x, int k, const char *c) { if (k == 0) { chiudi_dopo = true; salva(); } else if (k == 1) fin_elimina(f); else nx_resta(); }
static bool chiudi(Fin *x) { if (!cambiato()) return true; dialogo_apri(f, "Vuoi salvare le modifiche?", "Se non salvi, quello che hai scritto si perde.", NULL, "Salva", "Non salvare", "Annulla", 0, prima_di_chiudere); return false; }
static void cerca(bool avanti) { if (trova.t[0] && !testo_trova(&t, trova.t, avanti)) avvisa(f, "Non ho trovato “%.60s”", trova.t); f->sporca = true; }
static void misura(double d) { t.misura = fmax(10, fmin(40, t.misura + d)); f->sporca = true; }
static void scelto(Fin *x, int id) { if (id == 1) testo_copia(&t, true); if (id == 2) testo_copia(&t, false); if (id == 3) testo_incolla(&t); if (id == 4) { t.sel = 0; t.cur = t.n; } if (id == 5) testo_annulla(&t); titolo(); }
static void disegna(Fin *x) {
  char b[200], c[PATH_MAX]; bool st = f->l < 620;
  if (premuto(f, XK_s, ControlMask)) salva(); if (premuto(f, XK_s, ControlMask | ShiftMask)) salva_come(); if (premuto(f, XK_n, ControlMask)) nx_nexus("blocco", NULL); if (premuto(f, XK_o, ControlMask)) nx_nexus("esplora", casa("Documenti", c, sizeof c));
  if (premuto(f, XK_f, ControlMask)) { trova_aperto = true; f->fuoco = &trova; } if (premuto(f, XK_plus, ControlMask) || premuto(f, XK_plus, ControlMask | ShiftMask) || premuto(f, XK_KP_Add, ControlMask)) misura(1); if (premuto(f, XK_minus, ControlMask) || premuto(f, XK_KP_Subtract, ControlMask)) misura(-1);
  if (trova_aperto && premuto(f, XK_Escape, 0)) { trova_aperto = false; f->fuoco = NULL; } if (trova_aperto && f->fuoco == &trova) { if (premuto(f, XK_Return, 0)) cerca(true); if (premuto(f, XK_Return, ShiftMask)) cerca(false); } if (premuto(f, XK_F3, 0)) cerca(true); if (premuto(f, XK_F3, ShiftMask)) cerca(false); if (premuto(f, XK_0, ControlMask)) { t.misura = 15; f->sporca = true; }
  if (premuto(f, XK_w, ControlMask)) { if (chiudi(f)) { fin_elimina(f); return; } } if (f->prova && f->rotella && (f->mod & ControlMask)) { misura(-f->rotella); f->rotella = 0; }
  if (premuto(f, XK_F5, 0)) { char o[40]; time_t q = time(NULL); strftime(o, sizeof o, "%H:%M %d/%m/%Y", localtime(&q)); testo_sostituisci(&t, t.cur < t.sel ? t.cur : t.sel, t.cur < t.sel ? t.sel : t.cur, o, strlen(o)); }   // come nel Blocco note: ora e data
  riemp(f, (Rett){0, 0, f->l, f->a}, 0, T.superficie); riemp(f, (Rett){0, 0, f->l, 46}, 0, T.sfondo); double xx = 8;
#define T_(ico, nome, l) (xx += (st ? 36 : l) + 2, tasto(f, (Rett){xx - (st ? 36 : l) - 2, 7, st ? 36 : l, 32}, ico, st ? NULL : nome, PIATTO))
  if (T_("piu", "Nuovo", 88)) nx_nexus("blocco", NULL); if (T_("cartella", "Apri", 78)) nx_nexus("esplora", casa("Documenti", c, sizeof c)); if (T_("salva", "Salva", 84)) salva(); if (T_("scarica", "Salva con nome", 146)) salva_come();
  xx += 6; if (tasto_spento(f, (Rett){xx, 7, 34, 32}, "annulla", NULL, PIATTO, !t.ora)) testo_annulla(&t); xx += 36; if (tasto(f, (Rett){xx, 7, 34, 32}, "cerca", NULL, trova_aperto ? ACCESO : PIATTO)) { trova_aperto = !trova_aperto; f->fuoco = trova_aperto ? &trova : NULL; }
  if (tasto(f, (Rett){f->l - 44, 7, 34, 32}, "piu", NULL, PIATTO)) misura(1); scrivi_in(f, MEDIO, 12.5, (Rett){f->l - 76, 7, 32, 32}, CENTRO, T.tenue, (snprintf(b, sizeof b, "%.0f", t.misura), b)); if (tasto(f, (Rett){f->l - 110, 7, 34, 32}, "meno", NULL, PIATTO)) misura(-1);
  riemp(f, (Rett){0, 46, f->l, 1}, 0, T.bordo); double y = 47;
  if (trova_aperto) { riemp(f, (Rett){0, 47, f->l, 48}, 0, T.sfondo); double l = fmin(320, f->l - 130); campo(f, (Rett){10, 54, l, 34}, &trova, "Trova nel testo", "cerca"); if (tasto(f, (Rett){l + 16, 54, 34, 34}, "su", NULL, PIATTO)) cerca(false); if (tasto(f, (Rett){l + 52, 54, 34, 34}, "freccia", NULL, PIATTO)) cerca(true); if (tasto(f, (Rett){l + 88, 54, 34, 34}, "x", NULL, PIATTO)) { trova_aperto = false; f->fuoco = NULL; } riemp(f, (Rett){0, 95, f->l, 1}, 0, T.bordo); y = 96; }
  Rett z = {0, y, f->l, f->a - y - 28}; if (f->prova && f->giu_destro && !f->sopra_attivo && dentro(z, f->mx, f->my)) { bool s = t.cur != t.sel; Voce v[] = {{"Annulla", "annulla", "Ctrl+Z", 5, !t.ora, 0}, {0}, {"Taglia", "forbici", "Ctrl+X", 1, !s, 0}, {"Copia", "copia", "Ctrl+C", 2, !s, 0}, {"Incolla", "incolla", "Ctrl+V", 3, 0, 0}, {"Seleziona tutto", "spunta", "Ctrl+A", 4, 0, 0}}; menu_apri(f, f->mx, f->my, v, 6, scelto); }
  testo_giro(f, &t, z); titolo(); int r, k, p; testo_dove(&t, &r, &k, &p); riemp(f, (Rett){0, f->a - 28, f->l, 28}, 0, T.sfondo); riemp(f, (Rett){0, f->a - 28, f->l, 1}, 0, T.bordo); snprintf(b, sizeof b, "Riga %d, colonna %d  ·  %d %s", r, k, p, p == 1 ? "parola" : "parole"); scrivi_in(f, SANS, 12.5, (Rett){16, f->a - 27, f->l - 200, 27}, SINISTRA, T.tenue, b); scrivi_in(f, SANS, 12.5, (Rett){f->l - 190, f->a - 27, 174, 27}, DESTRA, cambiato() ? T.attenzione : T.tenue, cambiato() ? "Modifiche non salvate" : dove[0] ? "Salvato" : "");
}
int blocco(const char *file) {
  f = fin_nuova("Senza nome", "blocco", 760, 560, NORMALE, disegna, NULL); f->chiudi = chiudi; t.misura = 15; t.car = SANS; const char *e = file && *file ? apri(file) : NULL; titolo(); if (e) dialogo_apri(f, "Non riesco ad aprirlo", e, NULL, "Va bene", NULL, NULL, 0, NULL); fin_mostra(f, true); nx_ciclo(); return 0;
}
