// Le prove di file.c: quello che non deve mai succedere ai file dell'utente. Si lancia con strumenti/prove.sh
#define _GNU_SOURCE
#include "../src/file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static int male; static char D[200];
static const char *P(const char *n) { static char b[6][600]; static int k; k = (k + 1) % 6; snprintf(b[k], 600, "%s/%s", D, n); return b[k]; }
static void scrivi(const char *n, const char *t) { FILE *f = fopen(P(n), "w"); fputs(t, f); fclose(f); }
static bool vale(const char *n, const char *t) { size_t l; const char *e; char *b = leggi_tutto(P(n), 1 << 20, &l, &e); bool ok = b && !strcmp(b, t); free(b); return ok; }
static bool c_e(const char *n) { struct stat s; return !lstat(P(n), &s); }
static void ok(bool v, const char *t) { printf("%s  %s\n", v ? "OK  " : "MALE", t); male += !v; }
static const char *fa(int tipo, const char *a, const char *dest) { char *v[] = {(char *)a}; return operazione_qui(tipo, v, 1, dest); }
void nx_fd(int f, void (*c)(void *), void *d) { (void)f; (void)c; (void)d; }
static bool c_e_qui(const char *p) { return !access(p, F_OK); }
int main(void) {
  strcpy(D, "/tmp/prova-XXXXXX"); if (!mkdtemp(D)) return 1; setenv("HOME", D, 1); char n[300]; mkdir(P("Desktop"), 0755); mkdir(P("a"), 0755); mkdir(P("b"), 0755);
  ok(!crea(D, "Nuova", true, n, sizeof n) && !crea(D, "Nuova", true, n, sizeof n) && !strcmp(n, "Nuova (2)"), "una cartella con lo stesso nome diventa (2)");
  scrivi("a/uno.txt", "originale"); scrivi("b/uno.txt", "altro"); ok(rinomina(P("a"), "uno.txt", "x/y") != NULL, "un nome con la barra non passa"); scrivi("a/due.txt", "due");
  ok(rinomina(P("a"), "due.txt", "uno.txt") && vale("a/uno.txt", "originale") && vale("a/due.txt", "due"), "rinominare non copre un altro file");
  ok(!fa(COPIA, P("a/uno.txt"), P("b")) && vale("b/uno.txt", "altro") && vale("b/uno (2).txt", "originale"), "copiare non copre un altro file");
  ok(!fa(SPOSTA, P("a/uno.txt"), P("b")) && !c_e("a/uno.txt") && vale("b/uno (3).txt", "originale"), "spostare non copre un altro file");
  ok(!fa(SPOSTA, P("a/due.txt"), P("a")) && vale("a/due.txt", "due"), "spostare nello stesso posto non cambia niente");
  mkdir(P("a/dentro"), 0755); scrivi("a/dentro/tre.txt", "tre"); ok(fa(COPIA, P("a"), P("a/dentro")) && fa(SPOSTA, P("a"), P("a/dentro")) && c_e("a/dentro/tre.txt"), "una cartella non entra in se stessa");
  ok(!fa(COPIA, P("a"), P("b")) && vale("b/a/dentro/tre.txt", "tre"), "copiare una cartella copia tutto");
  ok(!fa(CESTINA, P("a/due.txt"), NULL) && !c_e("a/due.txt") && c_e(".local/share/Trash/files/due.txt"), "elimina mette nel cestino");
  scrivi("a/due.txt", "nuovo"); ok(!fa(RIPRISTINA, P(".local/share/Trash/files/due.txt"), NULL) && vale("a/due.txt", "nuovo") && vale("a/due (2).txt", "due"), "ripristinare non copre il file nuovo");
  symlink(P("b"), P("a/scorciatoia")); ok(!fa(ELIMINA, P("a/scorciatoia"), NULL) && c_e("b/uno.txt"), "eliminare un collegamento non tocca quello che indica");
  ok(!scrivi_sicuro(P("b/uno.txt"), "salvato", 7) && vale("b/uno.txt", "salvato"), "salvare scrive il testo nuovo"); chmod(P("b/uno.txt"), 0600); scrivi_sicuro(P("b/uno.txt"), "x", 1); struct stat s; stat(P("b/uno.txt"), &s); ok((s.st_mode & 0777) == 0600, "salvare tiene i permessi");
  if (getuid()) {} FILE *z = fopen("/dev/full", "w"); if (z) fclose(z); ok(scrivi_sicuro("/dev/full/x", "x", 1) != NULL, "se non si puo' scrivere lo dice");
  ok(confronta_nomi("foto 2", "foto 10") < 0 && confronta_nomi("Abc", "abd") < 0, "l'ordine dei nomi e' quello naturale"); ok(!fa(ELIMINA, P("b"), NULL) && !c_e("b"), "elimina toglie una cartella piena");
  mkdir("/media", 0755); mkdir("/media/provaxp", 0755); const char *XP[] = {"WINDOWS", "Musica", "Documents and Settings", "Documents and Settings/Mario", "Documents and Settings/Mario/Documenti", "Documents and Settings/Mario/Dati applicazioni"}; char w[300]; for (int i = 0; i < 6; i++) { snprintf(w, sizeof w, "/media/provaxp/%s", XP[i]); mkdir(w, 0755); }
  ok(protetto("/media/provaxp/WINDOWS") && protetto("/media/provaxp/windows/system32/x.dll") && protetto("/media/provaxp/ntldr") && protetto("/media/provaxp") && protetto("/media/provaxp/Documents and Settings/Mario") && protetto("/media/provaxp/Documents and Settings/Mario/Dati applicazioni/x"), "le cartelle di Windows sono protette");
  ok(!protetto("/media/provaxp/Musica/a.mp3") && !protetto("/media/provaxp/Documents and Settings/Mario/Documenti") && !protetto(P("a")), "i file dell'utente di Windows si possono togliere"); ok(fa(ELIMINA, "/media/provaxp/WINDOWS", NULL) && c_e_qui("/media/provaxp/WINDOWS") && !fa(ELIMINA, "/media/provaxp/Musica", NULL) && !c_e_qui("/media/provaxp/Musica"), "elimina rispetta la protezione");
  for (int i = 5; i >= 0; i--) { snprintf(w, sizeof w, "/media/provaxp/%s", XP[i]); rmdir(w); } rmdir("/media/provaxp");
  char c[300]; snprintf(c, sizeof c, "rm -rf '%s'", D); if (system(c)) {} printf(male ? "%d prove fallite\n" : "Tutto bene\n", male); return male != 0;
}
