#ifndef RN_H
#define RN_H

#include "lista.h"

#include <stdbool.h>
#include <stdio.h>

typedef struct rn RN;

RN *rn_criar(const char *criterio);
void rn_apagar(RN **x);
bool rn_inserir(RN *x, const char *chave, long long offset);
LISTA *rn_busca(RN *x, const char *chave);
int rn_altura(RN *x);
int rn_num_chaves(RN *x);
long long rn_comparacoes(void);
long long rn_rotacoes(void);
long long rn_recores(void);
void rn_reset_metricas(void);
bool rn_salvar_indice(RN *x, FILE *f);
RN *rn_recuperar_indice(FILE *f);

#endif
