#define _GNU_SOURCE
// Il guscio di Nexus OS: la scrivania, la barra in basso, il menu Start e la gestione delle finestre (spostarle, ingrandirle,
// affiancarle), con ombre e angoli tondi. Come su Windows 11: icone al centro della barra, scrivania con i file.
#include "sfondo.h"
#include "vista.h"
#include "negozio.h"
#include <X11/XF86keysym.h>
#include <X11/XKBlib.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xdamage.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/Xrender.h>
#include <fcntl.h>
#include <sys/inotify.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define TITOLO 36        // altezza della barra del titolo
#define BARRA 52         // altezza della barra in basso
#define TH px(TITOLO)     // le stesse, in pixel veri
#define BH px(BARRA)
#define PRESA 7          // bordo invisibile per ridimensionare
#define RAGGIO 5        // angoli tondi delle finestre
#define OMBRA 30         // quanto si allarga l'ombra

typedef struct Cli {     // una finestra aperta
  Window w, cor, presa; Fin *tit; int x, y, l, a, minl, mina; bool min, max, sola, pieno, era_max; int px, py, pl, pa; int ignora; char titolo[256], classe[64]; unsigned long usata; bool fissa, argb;
} Cli;
typedef struct { Window w; int x, y, l, a; bool vista_, argb; Pixmap pm; Picture pic; Damage dan; Visual *vis; Cli *c; } Strato;   // una finestra vista dal compositore

static int SL, SA; static Fin *scriv, *barra, *start, *pop, *nota, *giostra; static char nota_testo[200]; static double nota_fine;
static Fin *cursore_vol, *entrata;   // entrata: la schermata col nome, all'accensione
static struct { bool aperta; Window v[60]; int n, k; } alt;   // Alt+Tab: le finestre in ordine d'uso e quella scelta
static Pixmap tela_pm; static Picture vetro_pic; static Vista vista; static cairo_surface_t *carta; static char scelta[PATH_MAX + 8];
static Cli *cli[60]; static int n_cli; static Cli *attiva; static unsigned long contatore; static Window supporto;
static Strato strati[200]; static int n_strati; static bool ordine_nuovo = true; static int ev_danno, ev_randr;
static Picture tela, schermata; static XserverRegion guasto; static bool c_e_guasto; static Atom A[16];
enum { a_prot, a_chiudi, a_nome, a_utf8, a_attiva, a_lista, a_supp, a_wmsupp, a_stato, a_tipo, a_dialogo, a_fuoco };
static struct { int tipo; Cli *c; int mx, my, x, y, l, a, lato; bool mosso; int aggancio; } tira;   // cosa sto trascinando: 1 sposta, 2 ridimensiona
static Campo cerca; static char uscita; static double uscita_fine; static bool solo_super; static int cartello, cartello_chiuso;
static const struct { const char *app, *nome; } APP[] = {{"esplora", "Gestione file"}, {"firefox", "Firefox"}, {"blocco", "Editor di testo"}, {"impostazioni", "Impostazioni"}, {"attivita", "Gestione attività"}, {"negozio", "Nexus Store"}};
#define N_APP (negozio(NULL) ? 6 : 5)   // il negozio c'e' solo a 64 bit
#define N_FISSI 4   // quelli sempre nella barra (Gestione attivita' sta solo in Start)

// ---------------------------------------------------------------- compositore: mette insieme le finestre, solo dove e' cambiato qualcosa
static void rovina(int x, int y, int l, int a) { XRectangle r = {x, y, l, a}; if (l <= 0 || a <= 0) return; XserverRegion g = XFixesCreateRegion(dpy, &r, 1); XFixesUnionRegion(dpy, guasto, guasto, g); XFixesDestroyRegion(dpy, g); c_e_guasto = true; }
static void rovina_strato(Strato *s) { int m = s->c ? OMBRA + 10 : 0; rovina(s->x - m, s->y - m, s->l + 2 * m, s->a + 2 * m); }
static Cli *di_cornice(Window w) { for (int i = 0; i < n_cli; i++) if (cli[i]->cor == w) return cli[i]; return NULL; }
static Cli *di_finestra(Window w) { for (int i = 0; i < n_cli; i++) if (cli[i]->w == w) return cli[i]; return NULL; }
static Strato *strato(Window w) { for (int i = 0; i < n_strati; i++) if (strati[i].w == w) return &strati[i]; return NULL; }
static void strato_vuota(Strato *s) { if (s->pic) XRenderFreePicture(dpy, s->pic); if (s->pm) XFreePixmap(dpy, s->pm); s->pic = 0; s->pm = 0; }
static void strato_nuovo(Window w) {
  XWindowAttributes at; if (n_strati >= 200 || strato(w) || w == supporto || !XGetWindowAttributes(dpy, w, &at) || at.class == InputOnly) return;
  Strato *s = &strati[n_strati++]; *s = (Strato){.w = w, .x = at.x, .y = at.y, .l = at.width, .a = at.height, .vista_ = at.map_state == IsViewable, .vis = at.visual, .argb = at.depth == 32, .c = di_cornice(w)}; s->dan = XDamageCreate(dpy, w, XDamageReportRawRectangles); ordine_nuovo = true; if (s->vista_) rovina_strato(s);
}
static void strato_togli(Window w) { Strato *s = strato(w); if (!s) return; if (s->vista_) rovina_strato(s); strato_vuota(s); *s = strati[--n_strati]; ordine_nuovo = true; }
static void riordina(void) { Window r, p, *v; unsigned n; if (!XQueryTree(dpy, radice, &r, &p, &v, &n)) return; int k = 0; for (unsigned i = 0; i < n; i++) for (int j = k; j < n_strati; j++) if (strati[j].w == v[i]) { Strato t = strati[j]; strati[j] = strati[k]; strati[k++] = t; break; } if (v) XFree(v); ordine_nuovo = false; }

// L'ombra si disegna una volta sola in un quadratino, poi angoli e lati si riusano per ogni finestra.
static Picture om_ang[4], om_lato[4], masc[4], nero;
static Picture figura(cairo_surface_t *s, int x, int y, int l, int a, bool ripeti) {
  Pixmap p = XCreatePixmap(dpy, radice, l, a, 32); GC g = XCreateGC(dpy, p, 0, NULL); cairo_surface_flush(s); XImage *im = XCreateImage(dpy, NULL, 32, ZPixmap, 0, (char *)cairo_image_surface_get_data(s), cairo_image_surface_get_width(s), cairo_image_surface_get_height(s), 32, cairo_image_surface_get_stride(s));
  XPutImage(dpy, p, g, im, x, y, 0, 0, l, a); im->data = NULL; XDestroyImage(im); XFreeGC(dpy, g); XRenderPictureAttributes at = {.repeat = ripeti ? RepeatNormal : RepeatNone}; Picture q = XRenderCreatePicture(dpy, p, XRenderFindStandardFormat(dpy, PictStandardARGB32), CPRepeat, &at); XFreePixmap(dpy, p); return q;
}
static void prepara_figure(void) {
  int s = OMBRA + RAGGIO, n = 2 * s + 1; cairo_surface_t *o = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, n, n); double *v = calloc(n * n, sizeof *v);
  // l'ombra di un angolo e' il prodotto di due sfumature (gaussiane) sulle due direzioni
  double sig = 11; for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { double dx = x <= s ? x - OMBRA : n - 1 - x - OMBRA, dy = y <= s ? y - OMBRA : n - 1 - y - OMBRA; v[y * n + x] = 0.25 * (1 + erf((dx - 1) / (sig * M_SQRT2))) * (1 + erf((dy - 1) / (sig * M_SQRT2))); }
  uint32_t *d = (uint32_t *)cairo_image_surface_get_data(o); for (int i = 0; i < n * n; i++) d[i] = (uint32_t)(fmin(1, v[i]) * 0.5 * 255) << 24;
  cairo_surface_mark_dirty(o); free(v);
  om_ang[0] = figura(o, 0, 0, s, s, false); om_ang[1] = figura(o, s + 1, 0, s, s, false); om_ang[2] = figura(o, 0, s + 1, s, s, false); om_ang[3] = figura(o, s + 1, s + 1, s, s, false);
  om_lato[0] = figura(o, s, 0, 1, s, true); om_lato[1] = figura(o, s, s + 1, 1, s, true); om_lato[2] = figura(o, 0, s, s, 1, true); om_lato[3] = figura(o, s + 1, s, s, 1, true); cairo_surface_destroy(o);
  o = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 2 * RAGGIO, 2 * RAGGIO); cairo_t *c = cairo_create(o); cairo_arc(c, RAGGIO, RAGGIO, RAGGIO, 0, 2 * M_PI); cairo_fill(c); cairo_destroy(c); for (int i = 0; i < 4; i++) masc[i] = figura(o, i % 2 * RAGGIO, i / 2 * RAGGIO, RAGGIO, RAGGIO, false); cairo_surface_destroy(o);
  XRenderColor k = {0, 0, 0, 0xffff}; nero = XRenderCreateSolidFill(dpy, &k);
}
static void disegna_ombra(int x, int y, int l, int a) {
  int s = OMBRA + RAGGIO; y += 7; int x0 = x - OMBRA, y0 = y - OMBRA, x1 = x + l - RAGGIO, y1 = y + a - RAGGIO, lo = l - 2 * RAGGIO, al = a - 2 * RAGGIO;
  XRenderComposite(dpy, PictOpOver, om_ang[0], None, tela, 0, 0, 0, 0, x0, y0, s, s); XRenderComposite(dpy, PictOpOver, om_ang[1], None, tela, 0, 0, 0, 0, x1, y0, s, s); XRenderComposite(dpy, PictOpOver, om_ang[2], None, tela, 0, 0, 0, 0, x0, y1, s, s); XRenderComposite(dpy, PictOpOver, om_ang[3], None, tela, 0, 0, 0, 0, x1, y1, s, s);
  if (lo > 0) { XRenderComposite(dpy, PictOpOver, om_lato[0], None, tela, 0, 0, 0, 0, x0 + s, y0, lo, s); XRenderComposite(dpy, PictOpOver, om_lato[1], None, tela, 0, 0, 0, 0, x0 + s, y1, lo, s); } if (al > 0) { XRenderComposite(dpy, PictOpOver, om_lato[2], None, tela, 0, 0, 0, 0, x0, y0 + s, s, al); XRenderComposite(dpy, PictOpOver, om_lato[3], None, tela, 0, 0, 0, 0, x1, y0 + s, s, al); }
}
static void rifai_tela(void) { if (tela) { XRenderFreePicture(dpy, tela); XFreePixmap(dpy, tela_pm); } Pixmap p = tela_pm = XCreatePixmap(dpy, radice, SL, SA, DefaultDepth(dpy, schermo)); tela = XRenderCreatePicture(dpy, p, XRenderFindVisualFormat(dpy, DefaultVisual(dpy, schermo)), 0, NULL); rovina(0, 0, SL, SA); }
// Dall'alto in basso si toglie quello che e' coperto, poi dal basso in alto si disegna solo quello che si vede.
static void componi(void) {
  if (!c_e_guasto) return;
  if (ordine_nuovo) riordina();
  int m; XRectangle *rr = XFixesFetchRegion(dpy, guasto, &m); Region resta = XCreateRegion(); for (int i = 0; i < m; i++) XUnionRectWithRegion(&rr[i], resta, resta); if (rr) XFree(rr);
  XRectangle tutto = {0, 0, SL, SA}; Region sch = XCreateRegion(); XUnionRectWithRegion(&tutto, sch, sch); XIntersectRegion(resta, sch, resta); XDestroyRegion(sch); Region intera = XCreateRegion(); XUnionRegion(resta, intera, intera);
  static Region zona[200];
  for (int i = n_strati - 1; i >= 0; i--) {
    Strato *s = &strati[i]; zona[i] = NULL; if (!s->vista_ || XEmptyRegion(resta)) continue;
    if (!s->pic) { s->pm = XCompositeNameWindowPixmap(dpy, s->w); XRenderPictureAttributes at = {.subwindow_mode = IncludeInferiors}; s->pic = XRenderCreatePicture(dpy, s->pm, s->argb ? XRenderFindStandardFormat(dpy, PictStandardARGB32) : XRenderFindVisualFormat(dpy, s->vis), CPSubwindowMode, &at); }
    zona[i] = XCreateRegion(); XUnionRegion(resta, zona[i], zona[i]); if (s->argb && !s->c) continue;   // (le cornici hanno il vetro sotto: dietro non si vede altro)
    bool tonda = s->c && !s->c->max; int k = tonda ? RAGGIO : 0; Region pieno = XCreateRegion(); XRectangle a = {s->x, s->y + k, s->l, s->a - 2 * k > 0 ? s->a - 2 * k : 0}, b = {s->x + k, s->y, s->l - 2 * k > 0 ? s->l - 2 * k : 0, s->a}; XUnionRectWithRegion(&a, pieno, pieno); XUnionRectWithRegion(&b, pieno, pieno); XSubtractRegion(resta, pieno, resta); XDestroyRegion(pieno);
  }
  if (!XEmptyRegion(resta)) { XRenderSetPictureClipRegion(dpy, tela, resta); XRenderColor k = {0, 0, 0, 0xffff}; XRenderFillRectangle(dpy, PictOpSrc, tela, &k, 0, 0, SL, SA); }
  for (int i = 0; i < n_strati; i++) {
    if (!zona[i]) continue;
    Strato *s = &strati[i]; XRenderSetPictureClipRegion(dpy, tela, zona[i]); bool tonda = s->c && !s->c->max; int k = RAGGIO, l = s->l, a = s->a, x = s->x, y = s->y;
    if (tonda) {
      disegna_ombra(x, y, l, a);
      if (s->argb && T.vetro && vetro_pic) {   // prima lo sfondo sfocato, poi la finestra: il vetro segue le finestre da solo mentre si spostano
        XRenderComposite(dpy, PictOpSrc, vetro_pic, None, tela, x + k, y, 0, 0, x + k, y, l - 2 * k, a); XRenderComposite(dpy, PictOpSrc, vetro_pic, None, tela, x, y + k, 0, 0, x, y + k, k, a - 2 * k); XRenderComposite(dpy, PictOpSrc, vetro_pic, None, tela, x + l - k, y + k, 0, 0, x + l - k, y + k, k, a - 2 * k);
        XRenderComposite(dpy, PictOpOver, s->pic, None, tela, k, 0, 0, 0, x + k, y, l - 2 * k, a); XRenderComposite(dpy, PictOpOver, s->pic, None, tela, 0, k, 0, 0, x, y + k, k, a - 2 * k); XRenderComposite(dpy, PictOpOver, s->pic, None, tela, l - k, k, 0, 0, x + l - k, y + k, k, a - 2 * k);
        for (int q = 0; q < 4; q++) { int dx = q % 2 ? l - k : 0, dy = q / 2 ? a - k : 0; XRenderComposite(dpy, PictOpOver, vetro_pic, masc[q], tela, x + dx, y + dy, 0, 0, x + dx, y + dy, k, k); XRenderComposite(dpy, PictOpOver, s->pic, masc[q], tela, dx, dy, 0, 0, x + dx, y + dy, k, k); }
        XDestroyRegion(zona[i]); zona[i] = NULL; continue;
      }
      XRenderComposite(dpy, PictOpSrc, s->pic, None, tela, k, 0, 0, 0, x + k, y, l - 2 * k, k); XRenderComposite(dpy, PictOpSrc, s->pic, None, tela, 0, k, 0, 0, x, y + k, l, a - 2 * k); XRenderComposite(dpy, PictOpSrc, s->pic, None, tela, k, a - k, 0, 0, x + k, y + a - k, l - 2 * k, k);
      for (int q = 0; q < 4; q++) { int dx = q % 2 ? l - k : 0, dy = q / 2 ? a - k : 0; XRenderComposite(dpy, PictOpOver, s->pic, masc[q], tela, dx, dy, 0, 0, x + dx, y + dy, k, k); }
    } else if (s->argb && s->c && T.vetro && vetro_pic && !s->c->pieno) { XRenderComposite(dpy, PictOpSrc, vetro_pic, None, tela, x, y, 0, 0, x, y, l, a); XRenderComposite(dpy, PictOpOver, s->pic, None, tela, 0, 0, 0, 0, x, y, l, a); }
    else XRenderComposite(dpy, s->argb ? PictOpOver : PictOpSrc, s->pic, None, tela, 0, 0, 0, 0, x, y, l, a);
    XDestroyRegion(zona[i]); zona[i] = NULL;
  }
  if (tira.tipo == 1 && tira.aggancio) { int m2 = 10, h = SA - BH; XRenderSetPictureClipRegion(dpy, tela, intera); Colore c = esa(0xffffff); XRenderColor k = {c.r * 0.16 * 65535, c.g * 0.16 * 65535, c.b * 0.16 * 65535, 0.16 * 65535}; XRenderFillRectangle(dpy, PictOpOver, tela, &k, tira.aggancio == 3 ? SL / 2 + m2 : m2, m2, (tira.aggancio == 1 ? SL : SL / 2) - 2 * m2, h - 2 * m2); }
  XRenderSetPictureClipRegion(dpy, tela, intera); XRenderSetPictureClipRegion(dpy, schermata, intera); XRenderComposite(dpy, PictOpSrc, tela, None, schermata, 0, 0, 0, 0, 0, 0, SL, SA);
  XDestroyRegion(intera); XDestroyRegion(resta); XFixesSetRegion(dpy, guasto, NULL, 0); c_e_guasto = false; XSync(dpy, False);   // un quadro alla volta: se la scheda video e' lenta non si accumulano
}

// ---------------------------------------------------------------- finestre
static void lista_agli_altri(void) { Window v[60]; for (int i = 0; i < n_cli; i++) v[i] = cli[i]->w; XChangeProperty(dpy, radice, A[a_lista], XA_WINDOW, 32, PropModeReplace, (unsigned char *)v, n_cli); }
static void sopra_a_tutto(void) { XRaiseWindow(dpy, barra->x); if (attiva && attiva->pieno && !attiva->min) XRaiseWindow(dpy, attiva->cor); if (start->visibile) XRaiseWindow(dpy, start->x); if (nota->visibile) XRaiseWindow(dpy, nota->x); if (cursore_vol->visibile) XRaiseWindow(dpy, cursore_vol->x); if (giostra->visibile) XRaiseWindow(dpy, giostra->x); if (pop->visibile) XRaiseWindow(dpy, pop->x); if (entrata && entrata->visibile) XRaiseWindow(dpy, entrata->x); ordine_nuovo = true; }
// F11: per i nostri programmi lo gestiamo noi; Firefox ha il suo (nasconde anche le schede) e ce lo chiede con _NET_WM_STATE.
static void presa_f11(bool si) { static int ora = -1; if (ora == si) return; ora = si; static const unsigned bl[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask}; int k = XKeysymToKeycode(dpy, XK_F11); for (int i = 0; i < 4; i++) if (si) XGrabKey(dpy, k, bl[i], radice, False, GrabModeAsync, GrabModeAsync); else XUngrabKey(dpy, k, bl[i], radice); }
static void fuoco(Cli *c) { presa_f11(!c || strcmp(c->classe, "firefox"));
  Cli *p = attiva; attiva = c; Window w = c ? c->w : None; XChangeProperty(dpy, radice, A[a_attiva], XA_WINDOW, 32, PropModeReplace, (unsigned char *)&w, 1);
  if (c) { c->usata = ++contatore; XSetInputFocus(dpy, c->w, RevertToPointerRoot, CurrentTime); c->tit->sporca = true; } else XSetInputFocus(dpy, scriv->x, RevertToPointerRoot, CurrentTime);
  if (p && p != c) for (int i = 0; i < n_cli; i++) if (cli[i] == p) p->tit->sporca = true;
  barra->sporca = true;
}
static void porta_su(Cli *c) { if (c->min) { c->min = false; if (!c->max) XMapWindow(dpy, c->presa); XMapWindow(dpy, c->cor); } XRaiseWindow(dpy, c->presa); XRaiseWindow(dpy, c->cor); fuoco(c); sopra_a_tutto(); }
static Cli *piu_recente(Cli *tranne) { Cli *k = NULL; for (int i = 0; i < n_cli; i++) if (cli[i] != tranne && !cli[i]->min && (!k || cli[i]->usata > k->usata)) k = cli[i]; return k; }
static void riduci(Cli *c) { c->min = true; XUnmapWindow(dpy, c->cor); XUnmapWindow(dpy, c->presa); Cli *k = piu_recente(c); if (attiva == c) fuoco(k); }
// Mette la finestra al suo posto (x, y, l, a sono quelli del contenuto; la cornice ha 1 px di bordo e la barra del titolo).
static void sistema(Cli *c) {
  int bx = 1; XMoveResizeWindow(dpy, c->cor, c->x - bx, c->y - TH - 1, c->l + 2, c->a + TH + 2); XMoveResizeWindow(dpy, c->presa, c->x - bx - PRESA, c->y - TH - 1 - PRESA, c->l + 2 + 2 * PRESA, c->a + TH + 2 + 2 * PRESA);
  XMoveResizeWindow(dpy, c->w, 1, TH + 1, c->l, c->a); if (c->tit->pl != c->l || c->tit->pa != TH) fin_sposta(c->tit, 1, 1, c->l, TH); if (c->max) XUnmapWindow(dpy, c->presa); else if (!c->min) XMapWindow(dpy, c->presa);
  XConfigureEvent e = {.type = ConfigureNotify, .display = dpy, .event = c->w, .window = c->w, .x = c->x, .y = c->y, .width = c->l, .height = c->a}; XSendEvent(dpy, c->w, False, StructureNotifyMask, (XEvent *)&e);
}
static void pieno(Cli *c, bool si);
static void metti(Cli *c, int come) {   // 0 torna libera, 1 tutto schermo, 2 meta' sinistra, 3 meta' destra
  if (c->pieno) { pieno(c, false); if (!come) return; }
  if (!c->max && come && !c->sola) { c->px = c->x; c->py = c->y; c->pl = c->l; c->pa = c->a; }
  int h = SA - BH - TH; bool prima = c->max || c->sola; c->max = come == 1; c->sola = come > 1;
  if (come == 1) { c->x = 0; c->y = TH; c->l = SL; c->a = h; } else if (come) { c->x = come == 3 ? SL / 2 + 1 : 1; c->y = TH + 1; c->l = SL / 2 - 2; c->a = h - 2; } else if (prima) { c->x = c->px; c->y = c->py; c->l = c->pl; c->a = c->pa; }
  sistema(c); c->tit->sporca = true; rovina(0, 0, SL, SA);
}
// Un messaggio breve in basso al centro ("Premi F11 per uscire", "Schermata salvata").
static void avviso_breve(const char *t) { snprintf(nota_testo, sizeof nota_testo, "%s", t); int l = px(largo(MEDIO, 14, t, -1) + 48); fin_sposta(nota, (SL - l) / 2, SA - BH - px(62), l, px(40)); nota_fine = nx_ora() + 2600; nota->sporca = true; fin_mostra(nota, true); sopra_a_tutto(); }
static void disegna_nota(Fin *f) { riemp(f, (Rett){0, 0, f->l, f->a}, f->a / 2.0, T.tasto); scrivi_in(f, MEDIO, 14, (Rett){0, 0, f->l, f->a}, CENTRO, T.tasto_testo, nota_testo); }
// F11: la finestra copre tutto lo schermo, senza titolo ne' barra. Uscendo torna com'era prima.
static void pieno(Cli *c, bool si) {
  if (c->pieno == si || c->fissa) return;
  c->pieno = si; Atom st = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False); XChangeProperty(dpy, c->w, XInternAtom(dpy, "_NET_WM_STATE", False), XA_ATOM, 32, PropModeReplace, (unsigned char *)&st, si);
  if (si) { c->era_max = c->max; if (!c->max && !c->sola) { c->px = c->x; c->py = c->y; c->pl = c->l; c->pa = c->a; } c->max = true; c->sola = false; c->x = c->y = 0; c->l = SL; c->a = SA; sistema(c); porta_su(c); if (strcmp(c->classe, "firefox")) avviso_breve("Premi F11 per uscire dallo schermo intero"); }
  else { c->max = c->sola = false; if (c->era_max) { c->max = true; c->x = 0; c->y = TH; c->l = SL; c->a = SA - BH - TH; } else { c->x = c->px; c->y = c->py; c->l = c->pl; c->a = c->pa; } sistema(c); c->tit->sporca = true; fin_mostra(nota, false); porta_su(c); }
  rovina(0, 0, SL, SA);
}
static void chiudi(Cli *c) {
  Atom *p; int n; bool gentile = false; if (XGetWMProtocols(dpy, c->w, &p, &n)) { for (int i = 0; i < n; i++) if (p[i] == A[a_chiudi]) gentile = true; XFree(p); }
  if (gentile) { XEvent e = {.xclient = {.type = ClientMessage, .window = c->w, .message_type = A[a_prot], .format = 32, .data.l = {A[a_chiudi], CurrentTime}}}; XSendEvent(dpy, c->w, False, NoEventMask, &e); } else XKillClient(dpy, c->w);
}
static void leggi_titolo(Cli *c) { Atom t; int f; unsigned long n, r; unsigned char *p = NULL; c->titolo[0] = 0; if (!XGetWindowProperty(dpy, c->w, A[a_nome], 0, 64, False, A[a_utf8], &t, &f, &n, &r, &p) && p) snprintf(c->titolo, sizeof c->titolo, "%s", p); if (p) XFree(p); if (!c->titolo[0]) { char *s = NULL; if (XFetchName(dpy, c->w, &s) && s) { snprintf(c->titolo, sizeof c->titolo, "%s", s); XFree(s); } } if (c->tit) c->tit->sporca = true; barra->sporca = true; }

static void inizia(int tipo, Cli *c, int lato) { Window r, k; int x, y, a, b; unsigned m; XQueryPointer(dpy, radice, &r, &k, &x, &y, &a, &b, &m); if (!(m & Button1Mask)) return; tira = (typeof(tira)){.tipo = tipo, .c = c, .mx = x, .my = y, .x = c->x, .y = c->y, .l = c->l, .a = c->a, .lato = lato}; static const int cur[] = {0, CUR_ORIZZ, CUR_ORIZZ, 0, CUR_VERT, CUR_DIAG1, CUR_DIAG2, 0, CUR_VERT, CUR_DIAG2, CUR_DIAG1}; XGrabPointer(dpy, radice, False, PointerMotionMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, nx_cursore(tipo == 1 ? CUR_FRECCIA : cur[lato]), CurrentTime); }
// La barra del titolo: icona, nome e i tre tasti come su Windows 11 (46 px, chiudi rosso al passaggio).
static void disegna_titolo(Fin *f) {
  Cli *c = f->dati; bool att = c == attiva; fondo(f, (Rett){0, 0, f->l, f->a}, TESTATA); if (c->classe[0]) icona_app(f, c->classe, 12, 9, 18); scrivi_in(f, MEDIO, 13, (Rett){38, 0, f->l - 38 - 144, TITOLO}, SINISTRA, att ? T.testo : velo(T.tenue, 0.7), c->titolo);
  Colore k = att ? T.testo : T.tenue; double x = f->l - (c->fissa ? 46 : 138); int fa = 0; if (f->prova && f->giu && c != attiva) porta_su(c);
  for (int i = c->fissa ? 2 : 0; i < 3; i++, x += 46) {
    Rett r = {x, 0, 46, TITOLO}; bool s = sopra(f, r); if (s) riemp(f, r, 0, i == 2 ? esa(0xc42b1c) : velo(T.testo, 0.09));
    if (!f->prova) { Colore q = s && i == 2 ? esa(0xffffff) : k; cairo_t *cr = f->c; cairo_set_source_rgba(cr, q.r, q.g, q.b, q.a); cairo_set_line_width(cr, 1.1); double cx = x + 18, cy = 13; if (i == 0) { cairo_move_to(cr, cx, cy + 5.5); cairo_line_to(cr, cx + 10, cy + 5.5); } else if (i == 1 && c->max) { percorso_tondo(cr, (Rett){cx + 0.5, cy + 2.5, 7, 7}, 1); cairo_move_to(cr, cx + 2.5, cy + 2.5); cairo_line_to(cr, cx + 2.5, cy + 0.5); cairo_line_to(cr, cx + 9.5, cy + 0.5); cairo_line_to(cr, cx + 9.5, cy + 7.5); cairo_line_to(cr, cx + 7.5, cy + 7.5); } else if (i == 1) percorso_tondo(cr, (Rett){cx + 0.5, cy + 0.5, 9, 9}, 1); else { cairo_move_to(cr, cx + 0.5, cy + 0.5); cairo_line_to(cr, cx + 9.5, cy + 9.5); cairo_move_to(cr, cx + 9.5, cy + 0.5); cairo_line_to(cr, cx + 0.5, cy + 9.5); } cairo_stroke(cr); }
    if (cliccato(f, r)) fa = i + 1;
  }
  Rett z = {0, 0, f->l - (c->fissa ? 46 : 138), TITOLO}; if (f->prova && f->giu && dentro(z, f->mx, f->my)) { if (f->doppio && !c->fissa) { metti(c, c->max ? 0 : 1); f->premuto = false; } else { inizia(1, c, 0); f->premuto = false; } }
  if (fa == 1) riduci(c); if (fa == 2) metti(c, c->max ? 0 : 1); if (fa == 3) chiudi(c);
}
static void colora_cornice(Cli *c) { Colore k = T.chiaro ? T.bordo : mescola(T.testo, T.laterale, 0.2); double al = c->argb && T.vetro ? 0.75 : 1; XSetWindowBackground(dpy, c->cor, (unsigned long)(al * 255) << 24 | (unsigned)(k.r * al * 255) << 16 | (unsigned)(k.g * al * 255) << 8 | (unsigned)(k.b * al * 255)); XClearWindow(dpy, c->cor); }
static void gestisci(Window w) {
  XWindowAttributes at; if (n_cli >= 60 || di_finestra(w) || !XGetWindowAttributes(dpy, w, &at) || at.override_redirect) return;
  Cli *c = calloc(1, sizeof *c); c->w = w; c->l = at.width; c->a = at.height; c->minl = 200; c->mina = 100; XSizeHints h; long q; if (XGetWMNormalHints(dpy, w, &h, &q)) { if (h.flags & PMinSize) { if (h.min_width > 0) c->minl = h.min_width; if (h.min_height > 0) c->mina = h.min_height; } if ((h.flags & PMaxSize) && (h.flags & PMinSize) && h.max_width == h.min_width && h.max_height == h.min_height) c->fissa = true; }
  XClassHint ch; if (XGetClassHint(dpy, w, &ch)) { snprintf(c->classe, sizeof c->classe, "%s", ch.res_name ? ch.res_name : ""); if (ch.res_class && strcasestr(ch.res_class, "firefox")) strcpy(c->classe, "firefox"); if (ch.res_name) XFree(ch.res_name); if (ch.res_class) XFree(ch.res_class); }
  int hd = SA - BH - TH - 16; if (!c->fissa) { if (c->l > SL - 24) c->l = SL - 24; if (c->a > hd) c->a = hd; } int s = n_cli % 6 * 26; c->x = (SL - c->l) / 2 + s - 40; c->y = TH + (hd - c->a) / 2 + s - 20; if (c->x + c->l > SL - 8) c->x = SL - 8 - c->l; if (c->y + c->a > SA - BH - 8) c->y = SA - BH - 8 - c->a; if (c->x < 8) c->x = 8; if (c->y < TH + 6) c->y = TH + 6;
  c->argb = at.depth == 32; Visual *vis = c->argb ? at.visual : DefaultVisual(dpy, schermo);   // la cornice ha la stessa trasparenza della finestra
  XSetWindowAttributes sw = {.override_redirect = True, .event_mask = SubstructureRedirectMask | SubstructureNotifyMask, .background_pixel = 0, .border_pixel = 0, .colormap = c->argb ? at.colormap : DefaultColormap(dpy, schermo)}; if (c->argb && !sw.colormap) sw.colormap = XCreateColormap(dpy, radice, vis, AllocNone); c->cor = XCreateWindow(dpy, radice, c->x - 1, c->y - TH - 1, c->l + 2, c->a + TH + 2, 0, c->argb ? 32 : DefaultDepth(dpy, schermo), InputOutput, vis, CWOverrideRedirect | CWEventMask | CWBackPixel | CWBorderPixel | CWColormap, &sw); colora_cornice(c);
  sw.event_mask = ButtonPressMask | PointerMotionMask; c->presa = XCreateWindow(dpy, radice, 0, 0, 10, 10, 0, 0, InputOnly, CopyFromParent, CWOverrideRedirect | CWEventMask, &sw);
  c->tit = fin_nuova("", "titolo", ceil(c->l / nx_scala), TITOLO, c->argb ? TITOLO_VETRO : SENZA_BORDI, disegna_titolo, c); XReparentWindow(dpy, c->tit->x, c->cor, 1, 1); XAddToSaveSet(dpy, w); if (at.map_state == IsViewable) c->ignora++; XSetWindowBorderWidth(dpy, w, 0); XSelectInput(dpy, w, PropertyChangeMask); XReparentWindow(dpy, w, c->cor, 1, TH + 1);
  cli[n_cli++] = c; leggi_titolo(c); sistema(c); XMapWindow(dpy, w); fin_mostra(c->tit, true); XMapWindow(dpy, c->presa); XMapWindow(dpy, c->cor); XGrabButton(dpy, AnyButton, AnyModifier, w, False, ButtonPressMask, GrabModeSync, GrabModeAsync, None, None); porta_su(c); lista_agli_altri();
}
static void dimentica(Cli *c) {
  for (int i = 0; i < n_cli; i++) if (cli[i] == c) { memmove(cli + i, cli + i + 1, (n_cli - i - 1) * sizeof *cli); n_cli--; }
  if (tira.c == c) { tira.tipo = 0; XUngrabPointer(dpy, CurrentTime); } fin_elimina(c->tit); c->tit->dati = NULL; c->tit->visibile = false; Strato *s = strato(c->cor); if (s) { rovina_strato(s); s->c = NULL; } XReparentWindow(dpy, c->tit->x, radice, -5000, -5000); XDestroyWindow(dpy, c->cor); XDestroyWindow(dpy, c->presa); if (attiva == c) { attiva = NULL; fuoco(piu_recente(NULL)); } free(c); barra->sporca = true; lista_agli_altri();
}

// ---------------------------------------------------------------- il vetro: lo sfondo sfocato che si intravede dietro alla barra e al menu Start
// Si prepara una volta per sfondo (rimpicciolito e ammorbidito): mostrarlo costa come un colore pieno, anche su un PC lento.
static cairo_surface_t *vetro_;
#define VETRO 16
static void rifai_vetro(void) {
  int l = SL / VETRO + 2, a = SA / VETRO + 2; if (vetro_) cairo_surface_destroy(vetro_); vetro_ = cairo_image_surface_create(CAIRO_FORMAT_RGB24, l, a); cairo_t *c = cairo_create(vetro_); cairo_scale(c, 1.0 / VETRO, 1.0 / VETRO); cairo_set_source_surface(c, carta, 0, 0); cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_GOOD); cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_PAD); cairo_paint(c); cairo_destroy(c); cairo_surface_flush(vetro_);
  unsigned char *d = cairo_image_surface_get_data(vetro_); int st = cairo_image_surface_get_stride(vetro_), n = l > a ? l : a; unsigned char *t = malloc(n * 4);
  for (int giro = 0; giro < 2; giro++) { for (int y = 0; y < a; y++) { unsigned char *r = d + y * st; memcpy(t, r, l * 4); for (int x = 0; x < l; x++) for (int k = 0; k < 3; k++) { int p = x ? x - 1 : 0, q = x < l - 1 ? x + 1 : x; r[x * 4 + k] = (t[p * 4 + k] + 2 * t[x * 4 + k] + t[q * 4 + k] + 2) / 4; } }
    for (int x = 0; x < l; x++) { for (int y = 0; y < a; y++) memcpy(t + y * 4, d + y * st + x * 4, 4); for (int y = 0; y < a; y++) for (int k = 0; k < 3; k++) { int p = y ? y - 1 : 0, q = y < a - 1 ? y + 1 : y; d[y * st + x * 4 + k] = (t[p * 4 + k] + 2 * t[y * 4 + k] + t[q * 4 + k] + 2) / 4; } } }
  // un po' piu' saturo, come il vetro del sito (saturate 1.3)
  for (int y = 0; y < a; y++) for (int x = 0; x < l; x++) { unsigned char *p = d + y * st + x * 4; double g = p[0] * 0.07 + p[1] * 0.72 + p[2] * 0.21; for (int k = 0; k < 3; k++) { double v = g + (p[k] - g) * 1.3; p[k] = v < 0 ? 0 : v > 255 ? 255 : v; } }
  free(t); cairo_surface_mark_dirty(vetro_);
  // la copia grande sta nello schermo (server X): il compositore la mette sotto alle finestre
  if (vetro_pic) XRenderFreePicture(dpy, vetro_pic); cairo_surface_t *g = cairo_image_surface_create(CAIRO_FORMAT_RGB24, SL, SA); c = cairo_create(g); cairo_scale(c, VETRO, VETRO); cairo_set_source_surface(c, vetro_, 0, 0); cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_PAD); cairo_paint(c); cairo_destroy(c); cairo_surface_flush(g); int pr = DefaultDepth(dpy, schermo); Pixmap pm = XCreatePixmap(dpy, radice, SL, SA, pr); GC gc = XCreateGC(dpy, pm, 0, NULL); XImage *im = XCreateImage(dpy, DefaultVisual(dpy, schermo), pr, ZPixmap, 0, (char *)cairo_image_surface_get_data(g), SL, SA, 32, cairo_image_surface_get_stride(g)); XPutImage(dpy, pm, gc, im, 0, 0, 0, 0, SL, SA); im->data = NULL; XDestroyImage(im); XFreeGC(dpy, gc);
  vetro_pic = XRenderCreatePicture(dpy, pm, XRenderFindVisualFormat(dpy, DefaultVisual(dpy, schermo)), 0, NULL); XFreePixmap(dpy, pm); cairo_surface_destroy(g); rovina(0, 0, SL, SA);
}
// Disegna il vetro in `r`; (ox, oy) e' dove sta la finestra sullo schermo, `tinta` quanto lo copre il colore del tema.
static void vetro(Fin *f, Rett r, double raggio, double ox, double oy, Colore c, double tinta) {
  if (f->prova) return;
  cairo_save(f->c); percorso_tondo(f->c, r, raggio); cairo_clip(f->c); if (vetro_) { cairo_save(f->c); cairo_scale(f->c, 1 / nx_scala, 1 / nx_scala); cairo_translate(f->c, -ox, -oy); cairo_scale(f->c, VETRO, VETRO); cairo_set_source_surface(f->c, vetro_, 0, 0); cairo_pattern_set_extend(cairo_get_source(f->c), CAIRO_EXTEND_PAD); cairo_paint(f->c); cairo_restore(f->c); } cairo_set_source_rgba(f->c, c.r, c.g, c.b, vetro_ ? tinta : 1); cairo_paint(f->c); cairo_restore(f->c);
}
// ---------------------------------------------------------------- barra in basso
static Cli *finestre_di(const char *app, int *quante) { Cli *k = NULL; *quante = 0; for (int i = 0; i < n_cli; i++) if (!strcmp(cli[i]->classe, app)) { ++*quante; if (!k || cli[i]->usata > k->usata) k = cli[i]; } return k; }
static void apri_start(bool si);
static void apri_mia(const App *a) { char t[120]; apri_start(false); negozio_fa("apri", a); snprintf(t, sizeof t, "Apro %s… ci mette un po'", a->nome); avviso_breve(t); }
static void apri_app(const char *app) { fin_mostra(start, false); if (!strcmp(app, "firefox")) { if (nx_firefox(NULL)) avviso_breve("Apro Firefox… ci mette un po'"); else avviso_breve("Firefox non va su questo processore: è troppo vecchio"); } else nx_nexus(app, NULL); }
// Un menu che non appartiene a una finestra (tasto destro su Start, Alt+Spazio, piu' finestre dello stesso programma): sta in una finestrella sua.
static void apri_pop(double x, double y, bool in_su, const Voce *v, int n, void (*fatto)(Fin *, int)) {
  double l = 0, a = 38; for (int i = 0; i < n; i++) { a += v[i].nome ? 34 : 9; if (v[i].nome) l = fmax(l, largo(SANS, 13.5, v[i].nome, -1) + 58 + (v[i].scorciatoia ? largo(MONO, 11, v[i].scorciatoia, -1) + 24 : 0)); } l = px(fmax(190, ceil(l)) + 28); a = px(a); if (in_su) y -= a;
  x = fmax(0, fmin(x, SL - l)); y = fmax(0, fmin(y, SA - a)); fin_sposta(pop, x, y, l, a); menu_apri(pop, 14, 12, v, n, fatto); fin_mostra(pop, true); sopra_a_tutto(); XSetInputFocus(dpy, pop->x, RevertToPointerRoot, CurrentTime);
}
static void disegna_pop(Fin *f) { if (f->prova && !f->menu.aperto && f->visibile) { fin_mostra(f, false); if (!start->visibile) fuoco(attiva); } }
static void scelta_finestra(Fin *f, int i) { if (i < n_cli) porta_su(cli[i]); }
static char menu_nomi[60][80];
static void avviso_breve(const char *t); static void apri_mia(const App *a); static char start_nome[128]; static int n_mie; static const App *mie[6];   // le app prese dallo Store, per Start
static void apri_start(bool si) { if (si == start->visibile) return; if (si) { nome_utente(start_nome, sizeof start_nome); const App *v; int n = negozio(&v); n_mie = 0; for (int i = 0; i < n && n_mie < 6; i++) if (negozio_ha(&v[i])) mie[n_mie++] = &v[i]; int as = fmin(px(n_mie ? 650 : 540), SA - BH - 8); fin_sposta(start, (SL - px(620)) / 2, SA - BH - as, px(620), as); campo_metti(&cerca, ""); start->fuoco = &cerca; } fin_mostra(start, si); if (si) { sopra_a_tutto(); XSetInputFocus(dpy, start->x, RevertToPointerRoot, CurrentTime); } else fuoco(attiva); barra->sporca = true; }
static void leggi_num(const char *p, char *b, size_t n) { FILE *f = fopen(p, "r"); *b = 0; if (f) { if (fgets(b, n, f)) b[strcspn(b, "\n")] = 0; fclose(f); } }
static void mostra_scrivania(void) { static bool giu; bool aperte = piu_recente(NULL) != NULL; if (aperte) { for (int i = 0; i < n_cli; i++) if (!cli[i]->min) { cli[i]->min = true; XUnmapWindow(dpy, cli[i]->cor); XUnmapWindow(dpy, cli[i]->presa); } fuoco(NULL); giu = true; } else if (giu) { giu = false; for (unsigned long u = 0;;) { Cli *k = NULL; for (int i = 0; i < n_cli; i++) if (cli[i]->usata > u && (!k || cli[i]->usata < k->usata)) k = cli[i]; if (!k) break; u = k->usata; k->min = false; if (!k->max) XMapRaised(dpy, k->presa); XMapRaised(dpy, k->cor); if (u == contatore) break; } sopra_a_tutto(); fuoco(piu_recente(NULL)); } }
static void menu_sistema(Fin *f, int k);
// Tasto Windows+X, tasto destro su Start e Ctrl+Alt+Canc.
static void apri_menu_sistema(void) { static const Voce v[] = {{"Gestione file", "cartella", "Win+E", 3, 0, 0}, {"Impostazioni", "impostazioni", "Win+I", 4, 0, 0}, {"Mostra il desktop", "scrivania", "Win+D", 5, 0, 0}, {"Gestione attività", "attivita", "Ctrl+Maiusc+Esc", 6, 0, 0}, {"Rete", "wifi", NULL, 7, 0, 0}, {0}, {"Riavvia", "ricarica", NULL, 2, 0, 0}, {"Spegni", "spegni", NULL, 1, 0, 1}}; apri_start(false); apri_pop(SL / 2 - px(200), SA - BH + px(4), true, v, 8, menu_sistema); }
// I programmi della barra, in ordine: quelli di Nexus OS e poi le altre finestre aperte.
static int programmi(const char **v) { int n = 0; for (int i = 0; i < N_FISSI; i++) v[n++] = APP[i].app; for (int i = 0; i < n_cli && n < 40; i++) { bool c = false; for (int k = 0; k < n; k++) c |= !strcmp(v[k], cli[i]->classe); if (!c) v[n++] = cli[i]->classe; } return n; }
// Windows+1, 2, 3...: apre il programma in quel posto della barra, o passa alla sua finestra.
static void programma_numero(int i) { const char *v[40]; int q; if (i >= programmi(v)) return; Cli *c = finestre_di(v[i], &q); if (!q) { apri_app(v[i]); return; } if (c != attiva) { porta_su(c); return; } if (q == 1) { riduci(c); return; } for (int k = 0; k < n_cli; k++) if (!strcmp(cli[k]->classe, v[i]) && cli[k]->usata < c->usata) c = cli[k]; porta_su(c); }
// Il volume: 0-100 e muto, ricordati in ~/.config/nexus/volume. Lo applica /usr/share/nexus/volume.
static int vol = 70; static bool vol_muto; static double vol_fine; static bool vol_preso;
static void vol_applica(bool salva) { char a[8]; snprintf(a, sizeof a, "%d", vol); const char *v[] = {"/usr/share/nexus/volume", a, vol_muto ? "muto" : NULL, NULL}; nx_esegui(v); if (salva) { char p[600], t[24]; snprintf(t, sizeof t, "%d %d", vol, vol_muto); scrivi_sicuro(nx_config("volume", p, sizeof p), t, strlen(t)); } barra->sporca = cursore_vol->sporca = true; }
static void vol_leggi(void) { char b[40], p[600]; leggi_num(nx_config("volume", p, sizeof p), b, sizeof b); int m = 0; if (sscanf(b, "%d %d", &vol, &m) < 1) vol = 70; vol = vol < 0 ? 0 : vol > 100 ? 100 : vol; vol_muto = m; }
static void vol_mostra(double ms) { int l = px(270), a = px(56); fin_sposta(cursore_vol, SL - l - px(12), SA - BH - a - px(8), l, a); vol_fine = nx_ora() + ms; fin_mostra(cursore_vol, true); sopra_a_tutto(); }
static void vol_cambia(int d) { if (d) { vol += d; vol = vol < 0 ? 0 : vol > 100 ? 100 : vol; vol_muto = false; } else vol_muto = !vol_muto; vol_applica(true); vol_mostra(1600); }
static void disegna_volume(Fin *f) {
  vetro(f, (Rett){0, 0, f->l, f->a}, 5, SL - f->pl - px(12), SA - BH - f->pa - px(8), T.superficie, 0.6); contorno(f, (Rett){0, 0, f->l, f->a}, 14, velo(T.testo, 0.16), 1); bool z = vol_muto || !vol; Rett m = {8, 10, 36, 36}; if (sopra(f, m)) riemp(f, m, 9, velo(T.testo, 0.08)); icona(f, z ? "muto" : "volume", 16, 18, 20, T.testo); if (cliccato(f, m)) { vol_cambia(0); vol_fine = nx_ora() + 4000; }
  Rett b = {54, f->a / 2.0 - 3, f->l - 54 - 56, 6}, p = {46, 6, f->l - 46 - 48, f->a - 12}; riemp(f, b, 3, velo(T.testo, 0.18)); riemp(f, (Rett){b.x, b.y, b.l * vol / 100, 6}, 3, z ? T.tenue : T.testo); if (!f->prova) { cairo_set_source_rgb(f->c, T.testo.r, T.testo.g, T.testo.b); cairo_arc(f->c, b.x + b.l * vol / 100, b.y + 3, 7.5, 0, 2 * M_PI); cairo_fill(f->c); } char t[8]; snprintf(t, sizeof t, "%d", vol); scrivi_in(f, MEDIO, 14, (Rett){f->l - 46, 0, 32, f->a}, DESTRA, T.testo, t);
  if (f->prova) { if (f->dentro) vol_fine = nx_ora() + 1800; if (f->rotella) vol_cambia(f->rotella < 0 ? 4 : -4); if (f->giu && sopra(f, p)) vol_preso = true; if (vol_preso) { static double poi; int v = (int)round(fmax(0, fmin(1, (f->mx - b.x) / b.l)) * 100); if (v != vol) { vol = v; vol_muto = false; f->sporca = barra->sporca = true; if (nx_ora() > poi) { poi = nx_ora() + 90; vol_applica(false); } } vol_fine = nx_ora() + 2500; if (f->su || !f->premuto) { vol_preso = false; vol_applica(true); } } }
}
static void disegna_barra(Fin *f) {
  vetro(f, (Rett){0, 0, f->l, f->a}, 0, 0, SA - BH, T.laterale, 0.55); riemp(f, (Rett){0, 0, f->l, 1}, 0, velo(T.testo, 0.12));
  // al centro: Start, i programmi di Nexus OS, poi le altre finestre aperte
  const char *v[40]; int n = programmi(v);
  double w = 44, tot = (n + 1) * (w + 4), x = round((f->l - tot) / 2); if (x < 4) x = 4;
  Rett r = {x, 4, w, w}; bool s = sopra(f, r); if (start->visibile || s) { riemp(f, r, 9, velo(T.testo, start->visibile ? 0.13 : 0.08)); } if (!f->prova) logo(f->c, x + w / 2, 25, s ? 13 : 12, &T); if (cliccato(f, r)) { apri_start(!start->visibile); return; } if (f->prova && f->giu_destro && s) { apri_menu_sistema(); return; } x += w + 4;
  for (int i = 0; i < n; i++, x += w + 4) {
    r = (Rett){x, 4, w, w}; int q; Cli *c = finestre_di(v[i], &q); s = sopra(f, r); bool att = attiva && !strcmp(attiva->classe, v[i]); if (att) { riemp(f, r, 9, velo(T.testo, 0.13)); contorno(f, r, 9, velo(T.testo, 0.12), 1); } else if (s) riemp(f, r, 9, velo(T.testo, 0.08));
    icona_app(f, v[i], x + 8, 10, 28); if (q) { double lp = att ? 16 : 6; riemp(f, (Rett){x + (w - lp) / 2, 42, lp, 3}, 1.5, att ? T.testo : T.tenue); }
    if (cliccato(f, r)) {
      if (!q) apri_app(v[i]); else if (q == 1) { if (c == attiva) riduci(c); else porta_su(c); }
      else { Voce m[24]; int k = 0; for (int j = 0; j < n_cli && k < 20; j++) if (!strcmp(cli[j]->classe, v[i])) { snprintf(menu_nomi[j], 80, "%.70s", cli[j]->titolo); m[k++] = (Voce){menu_nomi[j], NULL, NULL, j, 0, 0}; } apri_pop(px(r.x - 80), SA - BH + px(4), true, m, k, scelta_finestra); } return;
    }
  }
  // a destra: ora, data, batteria
  time_t t = time(NULL); struct tm *g = localtime(&t); char a[16], b[24]; strftime(a, sizeof a, "%H:%M", g); strftime(b, sizeof b, "%d/%m/%Y", g); r = (Rett){f->l - 104, 4, 90, w}; scrivi_in(f, MEDIO, 13, (Rett){r.x, 8, 90, 18}, DESTRA, T.testo, a); scrivi_in(f, SANS, 12, (Rett){r.x, 26, 90, 18}, DESTRA, T.tenue, b);
  // lo stato della rete: un clic apre la pagina giusta delle Impostazioni
  static int rete_ = -1; static double rq; if (nx_ora() > rq) { rq = nx_ora() + 900; char z[300]; FILE *h = fopen("/run/nexus/rete", "r"); rete_ = 0; while (h && fgets(z, sizeof z, h)) { bool w_ = !strncmp(z, "wifi", 4); if (strstr(z, "|collegato|")) { if (rete_ != 3) rete_ = w_ ? 2 : 3; } else if (strstr(z, "|attesa|") && !rete_) rete_ = 1; } if (h) fclose(h); }
  static char cap[2][16] = {"", ""}; static double quando; if (nx_ora() > quando) { quando = nx_ora() + 20000; leggi_num("/sys/class/power_supply/BAT0/capacity", cap[0], 16); if (!cap[0][0]) leggi_num("/sys/class/power_supply/BAT1/capacity", cap[0], 16); leggi_num("/sys/class/power_supply/BAT0/status", cap[1], 16); if (!cap[1][0]) leggi_num("/sys/class/power_supply/BAT1/status", cap[1], 16); }
  if (cap[0][0]) { int p = atoi(cap[0]); double bx = f->l - 172; Colore k = p <= 15 ? T.errore : !strcmp(cap[1], "Charging") ? T.ok : T.testo; icona(f, "batteria", bx, 17, 20, T.tenue); riemp(f, (Rett){bx + 3.6, 25, 10.6 * p / 100, 4.8}, 1, k); char z[12]; snprintf(z, sizeof z, "%d%%", p); scrivi_in(f, SANS, 12, (Rett){bx + 24, 4, 44, w}, SINISTRA, T.tenue, z); }
  r = (Rett){f->l - (cap[0][0] ? 214 : 146), 8, 36, 36}; if (sopra(f, r)) riemp(f, r, 8, velo(T.testo, 0.08)); icona(f, rete_ == 3 ? "rete" : rete_ ? "wifi" : "wifino", r.x + 9, r.y + 9, 18, rete_ > 1 ? T.testo : velo(T.tenue, rete_ ? 0.6 : 0.8)); if (cliccato(f, r)) nx_nexus("impostazioni", "rete");
  r = (Rett){f->l - (cap[0][0] ? 252 : 184), 8, 36, 36}; if (sopra(f, r)) { riemp(f, r, 8, velo(T.testo, 0.08)); if (f->prova && f->rotella) vol_cambia(f->rotella < 0 ? 4 : -4); } icona(f, vol_muto || !vol ? "muto" : "volume", r.x + 9, r.y + 9, 18, T.testo); if (cliccato(f, r)) { if (cursore_vol->visibile) fin_mostra(cursore_vol, false); else vol_mostra(5000); }
  r = (Rett){f->l - 8, 0, 8, f->a}; if (sopra(f, r)) riemp(f, (Rett){f->l - 6, 10, 2, 32}, 1, T.tenue); if (cliccato(f, r)) mostra_scrivania();   // l'angolo in fondo mostra la scrivania
}

// ---------------------------------------------------------------- menu Start
static void comando_sistema(const char *t) { int d = open("/run/nexus/comandi", O_WRONLY | O_NONBLOCK | O_CLOEXEC); if (d >= 0) { if (write(d, t, strlen(t)) < 0) {} close(d); } }
static void esci(Fin *f, int come) { uscita = come == 1 ? 's' : 'r'; uscita_fine = nx_ora() + 90000; apri_start(false); for (int i = 0; i < n_cli; i++) { if (cli[i]->min) porta_su(cli[i]); chiudi(cli[i]); } }   // prima si chiude tutto: ogni programma puo' chiedere di salvare
static void menu_sistema(Fin *f, int k) { if (k <= 2) esci(f, k); else if (k == 3) nx_nexus("esplora", NULL); else if (k == 4) nx_nexus("impostazioni", NULL); else if (k == 6) nx_nexus("attivita", NULL); else if (k == 7) nx_nexus("impostazioni", "rete"); else mostra_scrivania(); }
static void controlla_uscita(void *d) { if (nota->visibile && nx_ora() > nota_fine) fin_mostra(nota, false); if (cursore_vol->visibile && !vol_preso && nx_ora() > vol_fine) fin_mostra(cursore_vol, false); if (!uscita) return; if (!n_cli) { sync(); comando_sistema(uscita == 's' ? "spegni\n" : "riavvia\n"); uscita = 0; } else if (nx_ora() > uscita_fine) { uscita = 0; avvisa(scriv, "Il PC resta acceso: c'è un programma ancora aperto"); } }
typedef struct { char nome[NAME_MAX + 1], perc[PATH_MAX]; bool cartella; } Trovato; static Trovato trovati[7]; static int n_trovati;
static void cerca_in(const char *dir, const char *q, int livello) { Elem *v; int n = elenca(dir, &v); for (int i = 0; i < n && n_trovati < 7; i++) { if (strcasestr(v[i].nome, q)) { Trovato *t = &trovati[n_trovati++]; snprintf(t->nome, sizeof t->nome, "%s", v[i].nome); snprintf(t->perc, sizeof t->perc, "%s/%s", dir, v[i].nome); t->cartella = v[i].cartella; } } for (int i = 0; i < n && n_trovati < 7 && livello < 3; i++) if (v[i].cartella) { char p[PATH_MAX]; if (snprintf(p, sizeof p, "%s/%s", dir, v[i].nome) < PATH_MAX) cerca_in(p, q, livello + 1); } free(v); }
static void apri_trovato(Trovato *t) { char p[PATH_MAX]; bool c = t->cartella; snprintf(p, sizeof p, "%s", t->perc); apri_start(false); if (c) nx_nexus("esplora", p); else apri_file(scriv, p); }
static void disegna_start(Fin *f) {
  double m = 14, l = f->l - 2 * m, a = f->a - 2 * m; Rett r = {m, m, l, a}; if (!f->prova) for (int i = 12; i > 0; i--) riemp(f, (Rett){m - i, m - i + 2, l + 2 * i, a + 2 * i}, 16 + i, velo(esa(0), 0.045)); vetro(f, r, 6, (SL - f->pl) / 2.0, SA - BH - f->pa, T.superficie, 0.6); contorno(f, r, 16, velo(T.testo, 0.16), 1); double x = m + 24, y = m + 22, lw = l - 48; char d[PATH_MAX];
  if (f->prova && premuto(f, XK_Escape, 0)) { apri_start(false); return; } bool invio = f->prova && (f->tasto == XK_Return || f->tasto == XK_KP_Enter);
  if (campo(f, (Rett){x, y, lw, 40}, &cerca, "Cerca un programma o un file", "cerca")) { n_trovati = 0; char c[600]; if (cerca.t[0]) cerca_in(casa("", c, sizeof c), cerca.t, 0); } y += 58;
  if (!cerca.t[0]) {
    scrivi_in(f, FORTE, 14, (Rett){x, y, lw, 22}, SINISTRA, T.testo, "Programmi"); y += 30; double w = lw / N_APP; for (int i = 0; i < N_APP; i++) { Rett q = {x + i * w, y, w - 4, 92}; if (sopra(f, q)) riemp(f, q, 11, velo(T.testo, 0.07)); icona_app(f, APP[i].app, q.x + (q.l - 42) / 2, y + 12, 42); scrivi_in(f, SANS, 12, (Rett){q.x, y + 62, q.l, 20}, CENTRO, T.testo, APP[i].nome); if (cliccato(f, q)) { apri_app(APP[i].app); return; } } y += 110;
    if (n_mie) { w = lw / 6; for (int i = 0; i < n_mie; i++) { Rett q = {x + i * w, y - 8, w - 4, 92}; if (sopra(f, q)) riemp(f, q, 11, velo(T.testo, 0.07)); negozio_icona(f->c, f->prova ? "" : mie[i]->id, q.x + (q.l - 42) / 2, y + 4, 42); scrivi_in(f, SANS, 12, (Rett){q.x, y + 54, q.l, 20}, CENTRO, T.testo, mie[i]->nome); if (cliccato(f, q)) { apri_mia(mie[i]); return; } } y += 102; }
    scrivi_in(f, FORTE, 14, (Rett){x, y, lw, 22}, SINISTRA, T.testo, "Le tue cartelle"); y += 30; static const char *const c[][2] = {{"Documenti", "foglio"}, {"Immagini", "immagine"}, {"Musica", "musica"}, {"Video", "video"}, {"Scaricati", "scarica"}, {"", "pc"}}; for (int i = 0; i < 6; i++) { Rett q = {x + i % 2 * (lw / 2 + 3), y + i / 2 * 42, lw / 2 - 3, 38}; if (sopra(f, q)) riemp(f, q, 9, velo(T.testo, 0.07)); icona(f, c[i][1], q.x + 10, q.y + 10, 18, T.tenue); scrivi_in(f, SANS, 13.5, (Rett){q.x + 40, q.y, q.l - 44, 38}, SINISTRA, T.testo, i == 5 ? "Questo PC" : c[i][0]); if (cliccato(f, q)) { apri_start(false); nx_nexus("esplora", i == 5 ? "pc:" : casa(c[i][0], d, sizeof d)); return; } }
  } else {
    int k = 0; for (int i = 0; i < N_APP; i++) if (strcasestr(APP[i].nome, cerca.t)) { Rett q = {x, y, lw, 44}; if (sopra(f, q) || !k) riemp(f, q, 10, velo(T.testo, 0.08)); icona_app(f, APP[i].app, x + 10, y + 8, 28); scrivi_in(f, MEDIO, 14, (Rett){x + 50, y, lw - 60, 44}, SINISTRA, T.testo, APP[i].nome); if (cliccato(f, q) || (invio && !k)) { apri_app(APP[i].app); return; } y += 46; k++; }
    { const App *v; int n = negozio(&v); for (int i = 0; i < n && y < m + a - 110; i++) if (strcasestr(v[i].nome, cerca.t) && negozio_ha(&v[i])) { Rett q = {x, y, lw, 44}; if (sopra(f, q) || !k) riemp(f, q, 10, velo(T.testo, 0.08)); if (!f->prova) negozio_icona(f->c, v[i].id, x + 10, y + 8, 28); scrivi_in(f, MEDIO, 14, (Rett){x + 50, y, lw - 60, 44}, SINISTRA, T.testo, v[i].nome); if (cliccato(f, q) || (invio && !k)) { apri_mia(&v[i]); return; } y += 46; k++; } }
    for (int i = 0; i < n_trovati && y < m + a - 110; i++) { Rett q = {x, y, lw, 44}; Trovato *t = &trovati[i]; if (sopra(f, q) || !k) riemp(f, q, 10, velo(T.testo, 0.08)); Elem e = {.cartella = t->cartella, .peso = 13 << 20}; snprintf(e.nome, sizeof e.nome, "%s", t->nome); icona_elem(f, "", &e, x + 10, y + 8, 28); scrivi_in(f, SANS, 14, (Rett){x + 50, y, lw - 60, 44}, SINISTRA, T.testo, t->nome); if (cliccato(f, q) || (invio && !k)) { apri_trovato(t); return; } y += 46; k++; }
    if (!k) scrivi_in(f, SANS, 14, (Rett){x, y + 20, lw, 30}, CENTRO, T.tenue, "Non ho trovato niente con questo nome");
  }
  y = m + a - 58; riemp(f, (Rett){m + 1, y, l - 2, 57}, 0, velo(T.laterale, 0.4)); riemp(f, (Rett){m + 1, y, l - 2, 1}, 0, velo(T.testo, 0.1)); if (!f->prova) logo(f->c, x + 13, y + 29, 12, &T); scrivi_in(f, MEDIO, 13.5, (Rett){x + 36, y, 200, 58}, SINISTRA, T.testo, start_nome[0] ? start_nome : "Nexus OS");
  Rett q = {m + l - 58, y + 11, 38, 36}; if (tasto(f, q, "spegni", NULL, PIATTO)) { static const Voce v[] = {{"Riavvia", "ricarica", NULL, 2, 0, 0}, {"Spegni", "spegni", NULL, 1, 0, 1}}; menu_apri(f, q.x - 150, q.y - 82, v, 2, esci); }
}

// ---------------------------------------------------------------- appunti in comune: i nostri programmi usano un file (nx.c), gli altri (Firefox) la selezione di X
#define APP_FILE "/tmp/.nexus-appunti"
static Atom X_CLIP, X_UTF8, X_TARG, X_NOI; static int ev_fixes, guardia; static double scritto_noi;
static void appunti_file(void *d) { char b[4096]; bool c = false; ssize_t n; while ((n = read(guardia, b, sizeof b)) > 0) for (ssize_t i = 0; i < n;) { struct inotify_event *v = (void *)(b + i); if (v->len && !strcmp(v->name, ".nexus-appunti")) c = true; i += sizeof *v + v->len; } if (c && nx_ora() > scritto_noi) XSetSelectionOwner(dpy, X_CLIP, supporto, CurrentTime); }
static void appunti_prepara(void) { int x; X_CLIP = XInternAtom(dpy, "CLIPBOARD", False); X_UTF8 = XInternAtom(dpy, "UTF8_STRING", False); X_TARG = XInternAtom(dpy, "TARGETS", False); X_NOI = XInternAtom(dpy, "_NEXUS_APPUNTI", False); XFixesQueryExtension(dpy, &ev_fixes, &x); XFixesSelectSelectionInput(dpy, radice, X_CLIP, XFixesSetSelectionOwnerNotifyMask); guardia = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); inotify_add_watch(guardia, "/tmp", IN_MOVED_TO); nx_fd(guardia, appunti_file, NULL); }
static bool appunti_evento(XEvent *e) {
  if (e->type == ev_fixes + XFixesSelectionNotify) { XFixesSelectionNotifyEvent *s = (void *)e; if (s->owner != None && s->owner != supporto) XConvertSelection(dpy, X_CLIP, X_UTF8, X_NOI, supporto, CurrentTime); return true; }   // un altro programma ha copiato qualcosa: lo si chiede
  if (e->type == SelectionNotify) { Atom t; int f; unsigned long n, r; unsigned char *p = NULL; if (e->xselection.property && !XGetWindowProperty(dpy, supporto, X_NOI, 0, 1 << 20, True, X_UTF8, &t, &f, &n, &r, &p) && p && t == X_UTF8 && n) { scritto_noi = nx_ora() + 400; appunti_metti((char *)p, n); } if (p) XFree(p); return true; }
  if (e->type == SelectionRequest) {   // un altro programma vuole incollare quello che abbiamo copiato noi
    XSelectionRequestEvent *q = &e->xselectionrequest; XSelectionEvent a = {.type = SelectionNotify, .requestor = q->requestor, .selection = q->selection, .target = q->target, .time = q->time, .property = q->property ? q->property : q->target};
    if (q->target == X_TARG) { Atom v[] = {X_TARG, X_UTF8, XA_STRING}; XChangeProperty(dpy, q->requestor, a.property, XA_ATOM, 32, PropModeReplace, (unsigned char *)v, 3); } else if (q->target == X_UTF8 || q->target == XA_STRING) { char *t = appunti_leggi(); size_t n = t ? strlen(t) : 0; if (n > 200000) n = 200000; XChangeProperty(dpy, q->requestor, a.property, q->target, 8, PropModeReplace, (unsigned char *)(t ? t : ""), n); free(t); } else a.property = None;
    XSendEvent(dpy, q->requestor, False, NoEventMask, (XEvent *)&a); return true;
  }
  return e->type == SelectionClear;
}
// ---------------------------------------------------------------- scrivania
static bool schermo_adatta(bool subito);
static void rifai_carta(void) { barra->sporca = start->sporca = true; sfondo_leggi(scelta, sizeof scelta); if (carta) cairo_surface_destroy(carta); carta = cairo_image_surface_create(CAIRO_FORMAT_RGB24, SL, SA); cairo_t *c = cairo_create(carta); sfondo_disegna(c, SL, SA, scelta); cairo_destroy(c); rifai_vetro(); scriv->sporca = true; }
static void quale_cartello(void) {
  char a[40], b[40], c[40], m[24]; leggi_num("/run/nexus/memoria", m, sizeof m); int k = 0; if (nx_installato(a, b, c) == 1 && !(cartello_chiuso & 2)) k = 1; else if (!strcmp(m, "temporanea") && !(cartello_chiuso & 4)) k = 2; else if (!access("/run/nexus/ora-dubbia", F_OK) && !(cartello_chiuso & 8)) k = 3; if (k != cartello) { cartello = k; scriv->sporca = true; }
}
static void disegna_scrivania(Fin *f) {
  if (!f->prova) { cairo_set_operator(f->c, CAIRO_OPERATOR_SOURCE); cairo_save(f->c); cairo_identity_matrix(f->c); cairo_set_source_surface(f->c, carta, 0, 0); cairo_paint(f->c); cairo_restore(f->c); cairo_set_operator(f->c, CAIRO_OPERATOR_OVER); } vista_giro(&vista, (Rett){0, 0, f->l, f->a - BARRA});
  if (!cartello || cartello_chiuso & 1 << cartello) return;
  // un cartello alla volta, il piu' importante: c'e' un aggiornamento, i file non restano, la data e' sbagliata
  static const struct { const char *titolo, *testo, *ico, *tasto, *pagina; double l; } C[] = {{0}, {"C'è un aggiornamento per questo PC", "I tuoi file restano al loro posto.", "scarica", "Aggiorna", "installa", 116}, {"Stai provando Nexus OS", "I file che crei spariscono quando spegni.", "disco", "Installa sul PC", "installa", 150}, {"L'orologio del PC si era fermato", "La data potrebbe essere sbagliata.", "orologio", "Controlla", "data", 116}};
  Rett r = {f->l - 356, f->a - BARRA - 104, 340, 88}; riemp(f, r, 14, velo(T.superficie, 0.72)); contorno(f, r, 14, velo(T.testo, 0.14), 1); scrivi_in(f, FORTE, 13.5, (Rett){r.x + 16, r.y + 10, 290, 20}, SINISTRA, T.testo, C[cartello].titolo); scrivi_in(f, SANS, 12.5, (Rett){r.x + 16, r.y + 30, 310, 18}, SINISTRA, T.tenue, C[cartello].testo);
  if (tasto(f, (Rett){r.x + 16, r.y + 52, C[cartello].l, 28}, C[cartello].ico, C[cartello].tasto, PIENO)) nx_nexus("impostazioni", C[cartello].pagina); if (tasto(f, (Rett){r.x + r.l - 36, r.y + 8, 28, 28}, "x", NULL, PIATTO)) { cartello_chiuso |= 1 << cartello; quale_cartello(); }
}
static void entra(Vista *w, const char *dir) { nx_nexus("esplora", dir); }
static void misura_nuova(int l, int a);
static void tema_nuovo(void) { misura_nuova(SL, SA); static char sc_[40]; char p_[600], b_[40]; leggi_num(nx_config("schermo", p_, sizeof p_), b_, sizeof b_); if (strcmp(sc_, b_)) { strcpy(sc_, b_); if (!strcmp(b_, "adatta")) schermo_adatta(true); } static bool ve; if (ve != T.vetro) { ve = T.vetro; rovina(0, 0, SL, SA); } static bool ch; static char to[16], sc[PATH_MAX]; char n[PATH_MAX]; sfondo_leggi(n, sizeof n); if (ch != T.chiaro || strcmp(to, T.tonalita) || strcmp(sc, n)) { rifai_carta(); ch = T.chiaro; strcpy(to, T.tonalita); strcpy(sc, n); } for (int i = 0; i < n_cli; i++) colora_cornice(cli[i]); }
static bool schermo_adatta(bool subito);
static void prest_guarda(void);
static void ogni_poco(void *d) { static char gia[200]; char nv[200] = ""; leggi_num("/run/nexus/driver-novita", nv, sizeof nv); if (nv[0] && strcmp(nv, gia)) { snprintf(gia, sizeof gia, "%s", nv); avviso_breve("Ho installato un driver che mancava a questo PC"); } static double prest_p; if (nx_ora() > prest_p) { prest_p = nx_ora() + 1900; prest_guarda(); } quale_cartello(); schermo_adatta(false); barra->sporca = true; if (entrata->visibile) entrata->sporca = true; static int min = -1; time_t t = time(NULL); int m = localtime(&t)->tm_min; if (m != min) { min = m; barra->sporca = true; } while (waitpid(-1, NULL, WNOHANG) > 0) {} }

// ---------------------------------------------------------------- eventi
static void misura_nuova(int l, int a) {
  static double sc; { char p_[600], t_[16]; static double s_; if (s_ != nx_scala) { s_ = nx_scala; snprintf(t_, sizeof t_, "%d", (int)round(nx_scala * 100)); scrivi_sicuro(nx_config("scala-ora", p_, sizeof p_), t_, strlen(t_)); } }   // (la legge chi apre Firefox)
  if (l == SL && a == SA && sc == nx_scala) return; bool misura = l != SL || a != SA; double sc_prima = sc ? sc : nx_scala; sc = nx_scala; SL = l; SA = a; if (misura) { rifai_tela(); rifai_carta(); } scriv->margine = BARRA; scriv->pezzi = true; fin_sposta(scriv, 0, 0, SL, SA); if (entrata) fin_sposta(entrata, 0, 0, SL, SA); fin_sposta(barra, 0, SA - BH, SL, BH); int as = fmin(px(540), SA - BH - 8); fin_sposta(start, (SL - px(620)) / 2, SA - BH - as, px(620), as); rovina(0, 0, SL, SA); if (sc_prima != nx_scala) for (int i = 0; i < n_cli; i++) if (!cli[i]->max && !cli[i]->sola && strcmp(cli[i]->classe, "firefox")) { cli[i]->l = cli[i]->l / sc_prima * nx_scala; cli[i]->a = cli[i]->a / sc_prima * nx_scala; } for (int i = 0; i < n_cli; i++) { Cli *c = cli[i]; if (c->pieno) { c->l = SL; c->a = SA; sistema(c); } else if (c->max) metti(c, 1); else { if (c->x > SL - 80) c->x = SL - 80; if (c->y > SA - BH - 40) c->y = SA - BH - 40; if (c->l > SL - 16) { c->l = SL - 16; c->x = 8; } if (c->a > SA - BH - TH - 16) { c->a = SA - BH - TH - 16; c->y = TH + 8; } sistema(c); } }
}
static int lato_presa(Cli *c, int x, int y) { int l = c->l + 2 + 2 * PRESA, a = c->a + TH + 2 + 2 * PRESA, k = 16; return (x < k ? 1 : x > l - k ? 2 : 0) | (y < k ? 4 : y > a - k ? 8 : 0); }
static void trascina(int x, int y) {
  Cli *c = tira.c; int dx = x - tira.mx, dy = y - tira.my; if (!tira.mosso && abs(dx) < 4 && abs(dy) < 4) return; tira.mosso = true;
  if (tira.tipo == 1) {
    if (c->max || c->sola) { double q = (double)(tira.mx - c->x) / c->l; int l = c->pl; c->px = x - q * l; c->py = tira.y; metti(c, 0); c->x = x - q * l; tira.x = c->x; tira.y = y + TH / 2; tira.mx = x; tira.my = y; dx = dy = 0; }
    c->x = tira.x + dx; c->y = tira.y + dy; if (c->y < TH) c->y = TH; if (c->y > SA - BH + 8) c->y = SA - BH + 8; int ag = c->fissa ? 0 : y <= 2 ? 1 : x <= 2 ? 2 : x >= SL - 3 ? 3 : 0; if (ag != tira.aggancio) { tira.aggancio = ag; rovina(0, 0, SL, SA); }
    XMoveWindow(dpy, c->cor, c->x - 1, c->y - TH - 1); XMoveWindow(dpy, c->presa, c->x - 1 - PRESA, c->y - TH - 1 - PRESA);
  } else {
    int l = tira.l, a = tira.a, nx = tira.x, ny = tira.y; if (tira.lato & 1) l -= dx; if (tira.lato & 2) l += dx; if (tira.lato & 4) a -= dy; if (tira.lato & 8) a += dy; if (l < c->minl) l = c->minl; if (a < c->mina) a = c->mina; if (a > SA) a = SA; if (l > SL) l = SL; if (tira.lato & 1) nx = tira.x + tira.l - l; if (tira.lato & 4) { ny = tira.y + tira.a - a; if (ny < TH) { a -= TH - ny; ny = TH; } }
    c->sola = false; c->x = nx; c->y = ny; c->l = l; c->a = a; sistema(c);
  }
}
// ---------------------------------------------------------------- tasti di Windows
// Alt+Tab (e Windows+Tab): finche' si tiene premuto Alt si vedono le finestre in un riquadro; lasciandolo si passa a quella scelta.
static void disegna_giostra(Fin *f) {
  riemp(f, (Rett){0, 0, f->l, f->a}, 18, velo(T.superficie, 0.86)); contorno(f, (Rett){0, 0, f->l, f->a}, 18, mescola(T.testo, T.bordo, 0.12), 1); int col = fmax(1, (f->l - 18) / 116);
  for (int i = 0; i < alt.n; i++) { Cli *c = di_finestra(alt.v[i]); if (!c) continue; Rett r = {12 + i % col * 116, 12 + i / col * 112, 110, 106}; if (i == alt.k) { prescelto(f, r, 12); evidenzia(f, r, 12); } icona_app(f, c->classe, r.x + 31, r.y + 14, 48); scrivi_in(f, i == alt.k ? MEDIO : SANS, 12.5, (Rett){r.x + 6, r.y + 74, 98, 22}, CENTRO, T.testo, c->titolo); }
}
static void alt_fine(bool vai) { alt.aperta = false; XUngrabKeyboard(dpy, CurrentTime); fin_mostra(giostra, false); Cli *c = vai && alt.n ? di_finestra(alt.v[alt.k]) : NULL; if (c) porta_su(c); else fuoco(attiva); }
static void alt_tab(int verso, unsigned tasto_tenuto) {
  if (alt.aperta) { alt.k = (alt.k + verso + alt.n) % alt.n; giostra->sporca = true; return; }
  if (!n_cli) return;
  apri_start(false); alt.n = 0; for (unsigned long u = (unsigned long)-1; alt.n < n_cli;) { Cli *b = NULL; for (int i = 0; i < n_cli; i++) if (cli[i]->usata < u && (!b || cli[i]->usata > b->usata)) b = cli[i]; if (!b) break; alt.v[alt.n++] = b->w; u = b->usata; }
  if (!alt.n) return;
  alt.k = !attiva ? 0 : verso > 0 ? 1 % alt.n : alt.n - 1; alt.aperta = true; int col = fmin(alt.n, fmax(1, (SL / nx_scala - 80) / 116)), righe = (alt.n + col - 1) / col, l = px(24 + col * 116 - 6), a = px(24 + righe * 112 - 6); fin_sposta(giostra, (SL - l) / 2, (SA - BH - a) / 2, l, a);
  XGrabKeyboard(dpy, radice, False, GrabModeAsync, GrabModeAsync, CurrentTime); Window r, k; int x, y, p, q; unsigned m; XQueryPointer(dpy, radice, &r, &k, &x, &y, &p, &q, &m); if (tasto_tenuto && !(m & tasto_tenuto)) { alt_fine(true); return; }   // Alt gia' lasciato: si cambia subito
  giostra->sporca = true; fin_mostra(giostra, true); sopra_a_tutto();
}
// Stamp salva lo schermo in Immagini (Alt+Stamp solo la finestra). Il file si scrive in un processo a parte, per non bloccare niente.
static void schermata_salva(bool finestra) {
  int x = 0, y = 0, l = SL, a = SA; if (finestra && attiva) { Cli *c = attiva; x = fmax(0, c->x - 1); y = fmax(0, c->y - (c->pieno ? 0 : TH + 1)); l = fmin(SL, c->x + c->l + 1) - x; a = fmin(SA, c->y + c->a + 1) - y; } if (l < 1 || a < 1) return;
  XImage *im = XGetImage(dpy, tela_pm, x, y, l, a, AllPlanes, ZPixmap); if (!im) return; char d[600], n[80], libero[300], p[1000]; time_t t = time(NULL); strftime(n, sizeof n, "Schermata %Y-%m-%d %H.%M.%S.png", localtime(&t)); casa("Immagini", d, sizeof d); nome_libero(d, n, libero, sizeof libero); snprintf(p, sizeof p, "%s/%s", d, libero);
  if (im->bits_per_pixel == 32) { pid_t k = fork(); if (!k) { cairo_surface_t *s = cairo_image_surface_create_for_data((unsigned char *)im->data, CAIRO_FORMAT_RGB24, l, a, im->bytes_per_line); _exit(cairo_surface_write_to_png(s, p) != CAIRO_STATUS_SUCCESS); } avviso_breve(k > 0 ? "Schermata salvata nella cartella Immagini" : "Non sono riuscito a salvare la schermata"); } XDestroyImage(im);
}
static Window menu_di; static void comando_finestra(Fin *f, int k) { Cli *c = di_finestra(menu_di); if (!c) return; if (k == 1) metti(c, 0); else if (k == 2) riduci(c); else if (k == 3) metti(c, 1); else if (k == 4) pieno(c, !c->pieno); else chiudi(c); }
static void menu_finestra(Cli *c) { bool g = c->max || c->sola; Voce v[] = {{"Ripristina", "annulla", NULL, 1, !g, 0}, {"Riduci a icona", "riduci", NULL, 2, 0, 0}, {"Ingrandisci", "adatta", NULL, 3, c->max || c->fissa, 0}, {"Schermo intero", "scrivania", "F11", 4, c->fissa, 0}, {0}, {"Chiudi", "x", "Alt+F4", 5, 0, 1}}; menu_di = c->w; apri_pop(c->x - 10, c->y - 8, false, v, 6, comando_finestra); }
// Alt+F (e Fn+F sui portatili che ce l'hanno): Risparmio, Bilanciata, Massime.
static const struct { const char *cod, *nome; } PREST[] = {{"risparmio", "Risparmio"}, {"bilanciata", "Bilanciate"}, {"massime", "Massime"}}; static int prest_ora = -1;
static void prest_avviso(int k) { char t[120]; snprintf(t, sizeof t, access("/sys/devices/system/cpu/cpufreq/policy0", F_OK) ? "Prestazioni: %s (questo processore però va a velocità fissa)" : "Prestazioni: %s", PREST[k].nome); avviso_breve(t); }
static void prest_guarda(void) { char b[24]; leggi_num("/run/nexus/prestazioni", b, sizeof b); for (int i = 0; i < 3; i++) if (!strcmp(b, PREST[i].cod) && i != prest_ora) { if (prest_ora >= 0) prest_avviso(i); prest_ora = i; } }
static void prest_prossima(void) { prest_guarda(); if (prest_ora < 0) prest_ora = 1; prest_ora = (prest_ora + 1) % 3; char t[60]; snprintf(t, sizeof t, "prestazioni %s\n", PREST[prest_ora].cod); comando_sistema(t); prest_avviso(prest_ora); }
// ---------------------------------------------------------------- l'entrata: ora, nome e "Entra". Compare una volta per accensione (e con Win+L). Non ha password: non protegge i file.
#define ENTRATO "/tmp/.nexus-entrato"
static Campo come_ti_chiami; static double saluto; static char chi[128];
static void entrata_via(void *d) { if (saluto && nx_ora() > saluto) { saluto = 0; fin_mostra(entrata, false); fuoco(attiva); rovina(0, 0, SL, SA); } else if (saluto) entrata->sporca = true; }
static void entrata_apri(void) { nome_utente(chi, sizeof chi); campo_metti(&come_ti_chiami, ""); entrata->fuoco = chi[0] ? NULL : &come_ti_chiami; saluto = 0; if (start->visibile) apri_start(false); fin_sposta(entrata, 0, 0, SL, SA); fin_mostra(entrata, true); sopra_a_tutto(); XSetInputFocus(dpy, entrata->x, RevertToPointerRoot, CurrentTime); }
static void entra_ora(void) { if (saluto) return; if (!chi[0] && come_ti_chiami.t[0]) { nome_utente_salva(come_ti_chiami.t); nome_utente(chi, sizeof chi); } FILE *g = fopen(ENTRATO, "w"); if (g) fclose(g); entrata->fuoco = NULL; saluto = nx_ora() + 900; entrata->sporca = true; }
static void disegna_entrata(Fin *f) {
  if (!f->prova) { cairo_set_source_rgb(f->c, 0, 0, 0); cairo_paint(f->c); } vetro(f, (Rett){0, 0, f->l, f->a}, 0, 0, 0, esa(0), 0.32); Colore b = esa(0xf6f3ec), t = velo(b, 0.75); double cx = f->l / 2.0, y = fmax(30, f->a * 0.13); char z[80];
  static const char *const G[] = {"domenica", "lunedì", "martedì", "mercoledì", "giovedì", "venerdì", "sabato"}, *const M[] = {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre"};
  time_t o = time(NULL); struct tm *q = localtime(&o); snprintf(z, sizeof z, "%02d:%02d", q->tm_hour, q->tm_min); scrivi_in(f, TITOLI, 76, (Rett){cx - 250, y, 500, 90}, CENTRO, b, z); snprintf(z, sizeof z, "%s %d %s", G[q->tm_wday], q->tm_mday, M[q->tm_mon]); scrivi_in(f, MEDIO, 18, (Rett){cx - 250, y + 94, 500, 28}, CENTRO, t, z);
  y = fmax(y + 170, f->a * 0.46); if (!f->prova) { riemp(f, (Rett){cx - 46, y, 92, 92}, 46, velo(b, 0.16)); contorno(f, (Rett){cx - 46, y, 92, 92}, 46, velo(b, 0.4), 1.2); }
  if (chi[0]) { snprintf(z, sizeof z, "%.*s", u8_avanti(chi, 0, strlen(chi)), chi); if (z[0] >= 'a' && z[0] <= 'z') z[0] -= 32; scrivi_in(f, TITOLI, 40, (Rett){cx - 46, y + 1, 92, 90}, CENTRO, b, z); } else icona(f, "persona", cx - 21, y + 25, 42, b); y += 108;
  if (saluto) { char s[180]; snprintf(s, sizeof s, chi[0] ? "Ciao, %s" : "Benvenuto", chi); scrivi_in(f, TITOLI, 27, (Rett){cx - 300, y, 600, 38}, CENTRO, b, s); return; }
  if (chi[0]) { scrivi_in(f, TITOLI, 27, (Rett){cx - 300, y, 600, 38}, CENTRO, b, chi); y += 54; } else { scrivi_in(f, MEDIO, 16, (Rett){cx - 300, y, 600, 26}, CENTRO, b, "Come ti chiami?"); y += 36; campo(f, (Rett){cx - 130, y, 260, 40}, &come_ti_chiami, "Il tuo nome", NULL); y += 54; }
  if (tasto(f, (Rett){cx - 65, y, 130, 38}, NULL, "Entra", PIENO) || (f->prova && (f->tasto == XK_Return || f->tasto == XK_KP_Enter))) entra_ora();
  Rett p = {f->l - 62, f->a - 62, 42, 42}; if (sopra(f, p)) riemp(f, p, 8, velo(b, 0.14)); icona(f, "spegni", p.x + 11, p.y + 11, 20, b); if (cliccato(f, p)) { static const Voce v[] = {{"Riavvia", "ricarica", NULL, 2, 0, 0}, {"Spegni", "spegni", NULL, 1, 0, 1}}; menu_apri(f, p.x - 150, p.y - 82, v, 2, esci); }
}
static bool tasto_globale(XKeyEvent *e) {
  KeySym k = XkbKeycodeToKeysym(dpy, e->keycode, 0, 0); bool su = e->state & Mod4Mask, sh = e->state & ShiftMask, ct = e->state & ControlMask;
  if (entrata->visibile) { solo_super = false; if (k != XF86XK_AudioRaiseVolume && k != XF86XK_AudioLowerVolume && k != XF86XK_AudioMute && k != XF86XK_MonBrightnessUp && k != XF86XK_MonBrightnessDown) return true; }   // finche' non si entra, niente scorciatoie
  if (alt.aperta) { if (k == XK_Escape) alt_fine(false); else if (k == XK_Tab || k == XK_Right) alt_tab(sh && k == XK_Tab ? -1 : 1, 0); else if (k == XK_Left) alt_tab(-1, 0); else if (k == XK_Return) alt_fine(true); return true; }
  if (k == XK_F11) { solo_super = false; if (attiva) pieno(attiva, !attiva->pieno); return true; }
  if (k == XF86XK_AudioRaiseVolume) { vol_cambia(5); return true; } if (k == XF86XK_AudioLowerVolume) { vol_cambia(-5); return true; } if (k == XF86XK_AudioMute) { vol_cambia(0); return true; }
  if (k == XF86XK_MonBrightnessUp || k == XF86XK_MonBrightnessDown) { comando_sistema(k == XF86XK_MonBrightnessUp ? "luce su\n" : "luce giu\n"); return true; }
  if (k == XK_Print && !su) { schermata_salva(e->state & Mod1Mask); return true; }
  if (ct && (e->state & Mod1Mask) && k == XK_Delete) { apri_menu_sistema(); return true; }
  if (ct && sh && k == XK_Escape) { int q; Cli *a = finestre_di("attivita", &q); if (a) porta_su(a); else nx_nexus("attivita", NULL); return true; }
  if (ct && !sh && k == XK_Escape) { apri_start(!start->visibile); return true; }
  if (k == XK_Super_L || k == XK_Super_R) { solo_super = true; return true; } solo_super = false;
  if (e->state & Mod1Mask) { if (k == XK_Tab) { alt_tab(sh ? -1 : 1, Mod1Mask); return true; } if (k == XK_f && !ct && !su) { prest_prossima(); return true; } if (k == XK_F4) { if (attiva) chiudi(attiva); else apri_menu_sistema(); return true; } if (k == XK_space && attiva) { menu_finestra(attiva); return true; } }
  if (!su) return false;
  if (k == XK_l) entrata_apri(); else if (k == XK_e) nx_nexus("esplora", NULL); else if (k == XK_i) nx_nexus("impostazioni", NULL); else if (k == XK_d) mostra_scrivania(); else if (k == XK_m) { if (sh ? !piu_recente(NULL) : piu_recente(NULL) != NULL) mostra_scrivania(); }
  else if (k == XK_s || k == XK_q || k == XK_r) apri_start(true); else if (k == XK_x) apri_menu_sistema(); else if (k == XK_Tab) alt_tab(sh ? -1 : 1, Mod4Mask); else if (k >= XK_1 && k <= XK_9) programma_numero(k - XK_1);
  else if (k == XK_Home) { for (int i = 0; i < n_cli; i++) if (cli[i] != attiva && !cli[i]->min) riduci(cli[i]); } else if (k == XK_Print) schermata_salva(false); else if (attiva && k == XK_Up) metti(attiva, 1); else if (attiva && k == XK_Left) metti(attiva, 2); else if (attiva && k == XK_Right) metti(attiva, 3); else if (attiva && k == XK_Down) { if (attiva->max || attiva->sola) metti(attiva, 0); else riduci(attiva); } else return false;
  return true;
}
static bool evento(XEvent *e) {
  if (appunti_evento(e)) return true;
  if (e->type == ev_danno + XDamageNotify) { XDamageNotifyEvent *d = (void *)e; Strato *s = strato(d->drawable); if (s && s->vista_) rovina(s->x + d->area.x, s->y + d->area.y, d->area.width, d->area.height); return true; }
  if (e->type == ev_randr + RRScreenChangeNotify) { XRRUpdateConfiguration(e); XRRScreenChangeNotifyEvent *r = (void *)e; misura_nuova(r->width, r->height); return true; }
  Cli *c;
  switch (e->type) {
    case CreateNotify: if (e->xcreatewindow.parent == radice) strato_nuovo(e->xcreatewindow.window); return true;
    case DestroyNotify: strato_togli(e->xdestroywindow.window); if ((c = di_finestra(e->xdestroywindow.window))) dimentica(c); return true;
    case MapNotify: { Strato *s = strato(e->xmap.window); if (s && e->xmap.event == radice) { s->c = di_cornice(s->w); strato_vuota(s); s->vista_ = true; ordine_nuovo = true; rovina_strato(s); } return true; }
    case UnmapNotify: { if (e->xunmap.event == radice) { Strato *s = strato(e->xunmap.window); if (s && s->vista_) { rovina_strato(s); s->vista_ = false; strato_vuota(s); } } if ((c = di_finestra(e->xunmap.window)) && e->xunmap.event == c->cor) { if (c->ignora) c->ignora--; else { XReparentWindow(dpy, c->w, radice, c->x, c->y); XRemoveFromSaveSet(dpy, c->w); dimentica(c); } } return true; }
    case ReparentNotify: if (e->xreparent.event == radice) { if (e->xreparent.parent == radice) strato_nuovo(e->xreparent.window); else strato_togli(e->xreparent.window); } return true;
    case ConfigureNotify: if (e->xconfigure.window == radice) { misura_nuova(e->xconfigure.width, e->xconfigure.height); return true; } if (e->xconfigure.event == radice) { Strato *s = strato(e->xconfigure.window); if (s) { if (s->vista_) rovina_strato(s); if (s->l != e->xconfigure.width || s->a != e->xconfigure.height) strato_vuota(s); s->x = e->xconfigure.x; s->y = e->xconfigure.y; s->l = e->xconfigure.width; s->a = e->xconfigure.height; if (s->vista_) rovina_strato(s); ordine_nuovo = true; } return true; } return false;
    case MapRequest: if ((c = di_finestra(e->xmaprequest.window))) porta_su(c); else { uscita = 0; gestisci(e->xmaprequest.window); } return true;
    case ConfigureRequest: { XConfigureRequestEvent *r = &e->xconfigurerequest; if ((c = di_finestra(r->window))) { if (!c->max && !c->sola) { if (r->value_mask & CWWidth) c->l = r->width; if (r->value_mask & CWHeight) c->a = r->height; } sistema(c); } else { XWindowChanges w = {r->x, r->y, r->width, r->height, r->border_width, r->above, r->detail}; XConfigureWindow(dpy, r->window, r->value_mask, &w); } return true; }
    case PropertyNotify: if (e->xproperty.window == radice && e->xproperty.atom == XInternAtom(dpy, "_NEXUS_VOLUME", False)) { vol_leggi(); vol_applica(false); return true; } if (e->xproperty.window == radice && e->xproperty.atom == XInternAtom(dpy, "_NEXUS_RESTA", False)) { uscita = 0; return true; } if ((c = di_finestra(e->xproperty.window))) { if (e->xproperty.atom == A[a_nome] || e->xproperty.atom == XA_WM_NAME) leggi_titolo(c); return true; } return false;
    case ClientMessage: if (e->xclient.message_type == A[a_attiva] && (c = di_finestra(e->xclient.window))) { porta_su(c); return true; }
      if (e->xclient.message_type == XInternAtom(dpy, "_NET_WM_STATE", False) && (c = di_finestra(e->xclient.window))) { Atom fs = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False), mv = XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT", False); long az = e->xclient.data.l[0]; if ((Atom)e->xclient.data.l[1] == fs || (Atom)e->xclient.data.l[2] == fs) pieno(c, az == 2 ? !c->pieno : az); else if ((Atom)e->xclient.data.l[1] == mv || (Atom)e->xclient.data.l[2] == mv) metti(c, az == 2 ? !c->max : az); return true; } return false;
    case KeyPress: if (e->xkey.window == radice) { tasto_globale(&e->xkey); return true; } return false;
    case KeyRelease: if (e->xkey.window == radice) { KeySym k = XkbKeycodeToKeysym(dpy, e->xkey.keycode, 0, 0); if (alt.aperta) { if (k == XK_Alt_L || k == XK_Alt_R || k == XK_Meta_L || k == XK_Super_L || k == XK_Super_R) alt_fine(true); return true; } if ((k == XK_Super_L || k == XK_Super_R) && solo_super) { solo_super = false; apri_start(!start->visibile); } return true; } return false;
    case MotionNotify: if (tira.tipo) { while (XCheckTypedEvent(dpy, MotionNotify, e)) {} trascina(e->xmotion.x_root, e->xmotion.y_root); return true; } for (int i = 0; i < n_cli; i++) if (cli[i]->presa == e->xmotion.window) { static const int cur[] = {0, CUR_ORIZZ, CUR_ORIZZ, 0, CUR_VERT, CUR_DIAG1, CUR_DIAG2, 0, CUR_VERT, CUR_DIAG2, CUR_DIAG1}; if (!cli[i]->fissa) XDefineCursor(dpy, cli[i]->presa, nx_cursore(cur[lato_presa(cli[i], e->xmotion.x, e->xmotion.y)])); return true; } return false;
    case ButtonRelease: if (tira.tipo) { XUngrabPointer(dpy, e->xbutton.time); int t = tira.tipo, ag = tira.aggancio; c = tira.c; tira.tipo = tira.aggancio = 0; if (t == 1 && tira.mosso) { if (ag) { c->px = tira.x; c->py = tira.y < TH + 20 ? TH + 30 : tira.y; c->pl = c->l; c->pa = c->a; metti(c, ag); c->px = (SL - c->pl) / 2; c->py = TH + 40; } else sistema(c); } return true; } return false;
    case ButtonPress:
      if (start->visibile && e->xbutton.window != start->x && e->xbutton.window != barra->x) apri_start(false);
      if (pop->visibile && e->xbutton.window != pop->x) { pop->menu.aperto = false; fin_mostra(pop, false); fuoco(attiva); }
      if (scriv->menu.aperto && e->xbutton.window != scriv->x) { scriv->menu.aperto = false; scriv->sporca = true; }
      if (e->xbutton.window == scriv->x) { if (attiva) fuoco(NULL); else XSetInputFocus(dpy, scriv->x, RevertToPointerRoot, CurrentTime); return false; }
      if ((c = di_finestra(e->xbutton.window))) { if (c != attiva) porta_su(c); XAllowEvents(dpy, ReplayPointer, e->xbutton.time); return true; }
      for (int i = 0; i < n_cli; i++) if (cli[i]->presa == e->xbutton.window) { c = cli[i]; porta_su(c); int k = lato_presa(c, e->xbutton.x, e->xbutton.y); if (k && !c->fissa) inizia(2, c, k); return true; }
      return false;
  }
  return false;
}
static int errore_avvio; static int gia_uno(Display *d, XErrorEvent *e) { errore_avvio = 1; return 0; }
// Mette lo schermo a una misura precisa; se il monitor non ce l'ha in elenco (la finestra di VirtualBox puo' essere di qualsiasi misura) la crea.
static void schermo_misura(int l, int a) {
  l &= ~7; XRRScreenResources *r = XRRGetScreenResources(dpy, radice); if (!r) return; XRROutputInfo *o = NULL; RROutput out = 0; for (int i = 0; i < r->noutput && !o; i++) { XRROutputInfo *k = XRRGetOutputInfo(dpy, r, r->outputs[i]); if (k && k->connection == RR_Connected && k->crtc) { o = k; out = r->outputs[i]; } else if (k) XRRFreeOutputInfo(k); } if (!o) { XRRFreeScreenResources(r); return; }
  RRMode m = 0; for (int i = 0; i < o->nmode && !m; i++) for (int k = 0; k < r->nmode; k++) if (r->modes[k].id == o->modes[i] && (int)r->modes[k].width == l && (int)r->modes[k].height == a) { m = r->modes[k].id; break; }
  if (!m) { char n[32]; snprintf(n, sizeof n, "nexus-%dx%d", l, a); for (int k = 0; k < r->nmode; k++) if (!strcmp(r->modes[k].name, n)) m = r->modes[k].id; if (!m) { XRRModeInfo *i = XRRAllocModeInfo(n, strlen(n)); i->width = l; i->height = a; i->hSyncStart = l + 48; i->hSyncEnd = l + 80; i->hTotal = l + 160; i->vSyncStart = a + 3; i->vSyncEnd = a + 9; i->vTotal = a + 30; i->dotClock = (unsigned long)i->hTotal * i->vTotal * 60; i->modeFlags = RR_HSyncPositive | RR_VSyncNegative; m = XRRCreateMode(dpy, radice, i); XRRFreeModeInfo(i); } XRRAddOutputMode(dpy, out, m); XSync(dpy, False); }
  if (m) { XGrabServer(dpy); int w = l > SL ? l : SL, h = a > SA ? a : SA; XRRSetScreenSize(dpy, radice, w, h, w * 254 / 960, h * 254 / 960); Status st = XRRSetCrtcConfig(dpy, r, o->crtc, CurrentTime, 0, 0, m, RR_Rotate_0, &out, 1); if (st == RRSetConfigSuccess) XRRSetScreenSize(dpy, radice, l, a, l * 254 / 960, a * 254 / 960); else XRRSetScreenSize(dpy, radice, SL, SA, SL * 254 / 960, SA * 254 / 960); XUngrabServer(dpy); XSync(dpy, False); }
  XRRFreeOutputInfo(o); XRRFreeScreenResources(r);
}
// "Adatta allo schermo" (e' la scelta di partenza): in VirtualBox la misura della finestra, su un PC vero quella che il monitor preferisce.
static bool schermo_adatta(bool subito) {
  static char fatta[40]; char p[600], b[40], v[40]; int l, a; leggi_num(nx_config("schermo", p, sizeof p), b, sizeof b); if (sscanf(b, "%dx%d", &l, &a) == 2) { fatta[0] = 0; if (subito && (l != SL || a != SA)) schermo_misura(l, a); return true; }
  leggi_num("/run/nexus/schermo-virtuale", v, sizeof v); if (sscanf(v, "%dx%d", &l, &a) == 2) { if (strcmp(v, fatta) || subito) { strcpy(fatta, v); if ((l & ~7) != SL || a != SA) schermo_misura(l, a); } return true; } if (!subito) return false;
  XRRScreenResources *r = XRRGetScreenResourcesCurrent(dpy, radice); l = a = 0; for (int i = 0; r && i < r->noutput && !l; i++) { XRROutputInfo *k = XRRGetOutputInfo(dpy, r, r->outputs[i]); if (k && k->connection == RR_Connected && k->npreferred > 0) for (int q = 0; q < r->nmode; q++) if (r->modes[q].id == k->modes[0]) { l = r->modes[q].width; a = r->modes[q].height; } if (k) XRRFreeOutputInfo(k); } if (r) XRRFreeScreenResources(r); if (l && (l != SL || a != SA)) schermo_misura(l, a); return true;
}
static void schermo_salvato(void) { schermo_adatta(true); }
int guscio(void) {
  static const char *n[] = {"WM_PROTOCOLS", "WM_DELETE_WINDOW", "_NET_WM_NAME", "UTF8_STRING", "_NET_ACTIVE_WINDOW", "_NET_CLIENT_LIST", "_NET_SUPPORTING_WM_CHECK", "_NET_SUPPORTED"}; XInternAtoms(dpy, (char **)n, 8, False, A); int x, y, ev;
  int (*prima)(Display *, XErrorEvent *) = XSetErrorHandler(gia_uno); XSelectInput(dpy, radice, SubstructureRedirectMask | SubstructureNotifyMask | StructureNotifyMask | PropertyChangeMask); XSync(dpy, False); XSetErrorHandler(prima); if (errore_avvio) { fprintf(stderr, "nexus: c'e' gia' un desktop aperto\n"); return 1; }
  if (!XCompositeQueryExtension(dpy, &x, &y) || !XDamageQueryExtension(dpy, &ev_danno, &ev) || !XFixesQueryExtension(dpy, &x, &y) || !XRenderQueryExtension(dpy, &x, &y)) return 1;
  { Window r; int px, py; unsigned l, a, b, d; XGetGeometry(dpy, radice, &r, &px, &py, &l, &a, &b, &d); SL = l; SA = a; } if (XRRQueryExtension(dpy, &ev_randr, &ev)) XRRSelectInput(dpy, radice, RRScreenChangeNotifyMask); else ev_randr = 1000;
  XCompositeRedirectSubwindows(dpy, radice, CompositeRedirectManual); XRenderPictureAttributes at = {.subwindow_mode = IncludeInferiors}; schermata = XRenderCreatePicture(dpy, radice, XRenderFindVisualFormat(dpy, DefaultVisual(dpy, schermo)), CPSubwindowMode, &at); guasto = XFixesCreateRegion(dpy, NULL, 0); prepara_figure(); rifai_tela(); XDefineCursor(dpy, radice, nx_cursore(CUR_FRECCIA));
  supporto = XCreateSimpleWindow(dpy, radice, -10, -10, 1, 1, 0, 0, 0); XChangeProperty(dpy, radice, A[6], XA_WINDOW, 32, PropModeReplace, (unsigned char *)&supporto, 1); XChangeProperty(dpy, supporto, A[6], XA_WINDOW, 32, PropModeReplace, (unsigned char *)&supporto, 1); XChangeProperty(dpy, supporto, A[a_nome], A[a_utf8], 8, PropModeReplace, (unsigned char *)"Nexus", 5); Atom sup[] = {A[a_nome], A[a_attiva], A[a_lista], A[6], XInternAtom(dpy, "_NET_WM_STATE", False), XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False), XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT", False), XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ", False)}; XChangeProperty(dpy, radice, A[7], XA_ATOM, 32, PropModeReplace, (unsigned char *)sup, 8); appunti_prepara();
  Window r, p, *v = NULL; unsigned nv = 0; XQueryTree(dpy, radice, &r, &p, &v, &nv);   // finestre rimaste da prima (se il guscio e' ripartito)
  char d[600]; scriv = fin_nuova("Desktop", "scrivania", ceil(SL / nx_scala), ceil(SA / nx_scala), SENZA_BORDI, disegna_scrivania, NULL); fin_sposta(scriv, 0, 0, SL, SA); scriv->margine = BARRA; scriv->pezzi = true; vista_nuova(&vista, scriv, SCRIVANIA, entra); vista_cartella(&vista, casa("Desktop", d, sizeof d));
  barra = fin_nuova("Barra", "barra", ceil(SL / nx_scala), BARRA, SENZA_BORDI, disegna_barra, NULL); fin_sposta(barra, 0, SA - BH, SL, BH); int as = fmin(px(540), SA - BH - 8); start = fin_nuova("Start", "start", 620, 540, FLUTTUA, disegna_start, NULL); fin_sposta(start, (SL - px(620)) / 2, SA - BH - as, px(620), as); misura_nuova(SL, SA);
  entrata = fin_nuova("Entrata", "entrata", ceil(SL / nx_scala), ceil(SA / nx_scala), SENZA_BORDI, disegna_entrata, NULL);
  quale_cartello(); pop = fin_nuova("Menu", "menu", 200, 100, FLUTTUA, disegna_pop, NULL); nota = fin_nuova("Avviso", "avviso", 200, 44, FLUTTUA, disegna_nota, NULL); cursore_vol = fin_nuova("Volume", "volume", 270, 56, FLUTTUA, disegna_volume, NULL); vol_leggi(); giostra = fin_nuova("Finestre", "finestre", 200, 150, FLUTTUA, disegna_giostra, NULL);
  rifai_carta(); nx_evento = evento; nx_dopo = componi; nx_tema_cambiato = tema_nuovo; fin_mostra(scriv, true); XLowerWindow(dpy, scriv->x); fin_mostra(barra, true); XSetInputFocus(dpy, scriv->x, RevertToPointerRoot, CurrentTime);
  for (unsigned i = 0; i < nv; i++) { strato_nuovo(v[i]); XWindowAttributes w; if (XGetWindowAttributes(dpy, v[i], &w) && w.map_state == IsViewable && !w.override_redirect) gestisci(v[i]); } if (v) XFree(v);
  static const unsigned bl[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
  static const struct { KeySym k; unsigned m; } G[] = {{XF86XK_AudioRaiseVolume, 0}, {XF86XK_AudioLowerVolume, 0}, {XF86XK_AudioMute, 0}, {XF86XK_MonBrightnessUp, 0}, {XF86XK_MonBrightnessDown, 0}, {XK_Print, 0}, {XK_Print, Mod1Mask}, {XK_Tab, Mod1Mask | ShiftMask}, {XK_space, Mod1Mask}, {XK_f, Mod1Mask}, {XK_Escape, ControlMask}, {XK_Escape, ControlMask | ShiftMask}, {XK_Delete, ControlMask | Mod1Mask}}; for (size_t j = 0; j < sizeof G / sizeof *G; j++) if (XKeysymToKeycode(dpy, G[j].k)) for (int i = 0; i < 4; i++) XGrabKey(dpy, XKeysymToKeycode(dpy, G[j].k), G[j].m | bl[i], radice, False, GrabModeAsync, GrabModeAsync);
  for (int i = 0; i < 4; i++) { XGrabKey(dpy, XKeysymToKeycode(dpy, XK_Super_L), bl[i], radice, False, GrabModeAsync, GrabModeAsync); XGrabKey(dpy, XKeysymToKeycode(dpy, XK_Super_R), bl[i], radice, False, GrabModeAsync, GrabModeAsync); XGrabKey(dpy, XKeysymToKeycode(dpy, XK_Tab), Mod1Mask | bl[i], radice, False, GrabModeAsync, GrabModeAsync); XGrabKey(dpy, XKeysymToKeycode(dpy, XK_F4), Mod1Mask | bl[i], radice, False, GrabModeAsync, GrabModeAsync); }
  schermo_salvato(); if (access(ENTRATO, F_OK)) entrata_apri(); nx_ogni(150, entrata_via, NULL); vol_applica(false); nx_ogni(1000, ogni_poco, NULL); nx_ogni(250, controlla_uscita, NULL); nx_ciclo(); return 0;
}
