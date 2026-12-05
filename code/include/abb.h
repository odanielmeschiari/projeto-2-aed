#ifndef ABB_H
#define ABB_H

#include "lista.h"

#include <stdbool.h>
#include <stdio.h>

typedef struct abb ABB;

ABB *abb_criar(const char *criterio);
void abb_apagar(ABB **x);
bool abb_inserir(ABB *x, const char *chave, long long offset);
LISTA *abb_busca(ABB *x, const char *chave);
int abb_altura(ABB *x);
int abb_num_chaves(ABB *x);
long long abb_comparacoes(void);
void abb_reset_metricas(void);
bool abb_salvar_indice(ABB *x, FILE *f);
ABB *abb_recuperar_indice(FILE *f);

#endif
