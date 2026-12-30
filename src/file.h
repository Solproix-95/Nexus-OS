// file: tutto quello che Nexus OS fa sui file. Regola: niente si sovrascrive e niente si cancella senza averlo chiesto.
#pragma once
#include <limits.h>
#include <stdbool.h>
#include <sys/types.h>
#include <time.h>

typedef struct { char nome[NAME_MAX + 1]; bool cartella, scelto; off_t peso; time_t quando; int speciale, gx, gy; } Elem;   // gx, gy: la casella sulla scrivania
enum { SP_NIENTE, SP_PC, SP_CESTINO };                      // elementi fissi della scrivania
enum { COPIA, SPOSTA, CESTINA, ELIMINA, RIPRISTINA };       // le operazioni lunghe

int elenca(const char *dir, Elem **v);                       // in ordine: cartelle prima, poi i nomi (2 prima di 10)
int confronta_nomi(const char *a, const char *b);
void nome_libero(const char *dir, const char *nome, char *fuori, size_t n);   // "Lista.txt" -> "Lista (2).txt" se c'e' gia'
const char *crea(const char *dir, const char *nome, bool cartella, char *creato, size_t n);     // NULL = fatto, se no cosa non va
const char *protetto(const char *percorso);                   // perche' non si puo' toccare (file di sistema di Windows), o NULL
const char *rinomina(const char *dir, const char *da, const char *a);
// Le operazioni lunghe girano in un processo a parte, cosi' la finestra non si blocca. Alla fine si chiama `fatto`.
bool operazione(int tipo, char **percorsi, int n, const char *dest, void (*fatto)(void *, const char *errore), void *dati);
const char *operazione_qui(int tipo, char **percorsi, int n, const char *dest);   // la stessa cosa, subito (la usano le prove)
const char *scrivi_sicuro(const char *percorso, const char *t, size_t n);     // file provvisorio + rinomina
char *leggi_tutto(const char *percorso, size_t max, size_t *n, const char **errore);
const char *casa(const char *sotto, char *b, size_t n);      // ~/Documenti e simili
const char *cestino_file(void);
void nome_utente(char *b, size_t n);                         // come si chiama chi usa il PC (vuoto se non l'ha detto)
void nome_utente_salva(const char *nome);
void peso_umano(long long b, char *t, size_t n);
const char *spiega(int e);                                   // un errore del sistema detto in parole semplici
bool finisce(const char *nome, const char *const *est);      // ha una di queste estensioni?
bool e_immagine(const char *n); bool e_testo(const char *n); bool e_windows(const char *n);
bool sembra_testo(const char *percorso);
