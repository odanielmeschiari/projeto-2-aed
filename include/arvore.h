#ifndef ARVORE_H
#define ARVORE_H

#include "abb.h"
#include "avl.h"
#include "lista.h"
#include "rn.h"

#include <stdbool.h>
#include <stdio.h>

void *arvore_criar(const char *tipo, const char *criterio);
void arvore_apagar(const char *tipo, void **x);
bool arvore_inserir(const char *tipo, void *x, const char *chave, long long offset);
LISTA *arvore_busca(const char *tipo, void *x, const char *chave);
int arvore_altura(const char *tipo, void *x);
int arvore_num_chaves(const char *tipo, void *x);
long long arvore_comparacoes(const char *tipo);
long long arvore_rotacoes(const char *tipo);
long long arvore_recores(const char *tipo);
void arvore_reset_metricas(const char *tipo);
bool arvore_salvar_indice(const char *tipo, void *x, FILE *f);
void *arvore_recuperar_indice(const char *tipo, FILE *f);

#endif
