#include "lista.h"
#include "rn.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERMELHO 0
#define PRETO 1

typedef struct node {
	LISTA *lista;
	int cor;
	char *chave;
	struct node *esq;
	struct node *dir;
} NODE;

struct rn {
	char *criterio;
	NODE *raiz;
};

// metricas de desempenho, zeradas em rn_reset_metricas
static long long metric_comparacoes, metric_rotacoes, metric_recores;

// funcoes estaticas

static char *duplicar_str(const char *s) {
	if (s == NULL) return NULL;
	size_t tam = strlen(s) + 1;
	char *copia = (char *)malloc(tam);
	if (copia != NULL) {
		memcpy(copia, s, tam);
	}
	return copia;
}

static NODE *node_criar(const char *chave, long long offset, int cor) {
	if (chave == NULL || offset < 0) return NULL;
	NODE *novo = (NODE *)malloc(sizeof(NODE));
	if (novo == NULL) return NULL;

	novo->chave = duplicar_str(chave);
	novo->lista = lista_criar();
	novo->cor = cor;
	novo->esq = NULL;
	novo->dir = NULL;

	if (novo->chave == NULL || novo->lista == NULL || !lista_inserir(novo->lista, offset)) {
		free(novo->chave);
		lista_apagar(&novo->lista);
		free(novo);
		return NULL;
	}
	return novo;
}

static bool eh_numero(const char *texto, double *saida) {
	if (texto == NULL || *texto == '\0') return false;
	while (isspace((unsigned char)*texto)) texto++;
	if (*texto == '\0') return false;

	char *fim = NULL;
	double valor = strtod(texto, &fim);
	while (isspace((unsigned char)*fim)) fim++;
	if (*fim != '\0') return false;

	if (saida != NULL) *saida = valor;
	return true;
}

static int comparar_chaves(const char *a, const char *b) {
	metric_comparacoes++;
	double num_a = 0.0, num_b = 0.0;
	if (eh_numero(a, &num_a) && eh_numero(b, &num_b)) {
		if (num_a < num_b) return -1;
		if (num_a > num_b) return 1;
		return 0;
	}
	int cmp = strcmp(a, b);
	if (cmp < 0) return -1;
	if (cmp > 0) return 1;
	return 0;
}

static void node_apagar(NODE **x) {
	if (x == NULL || *x == NULL) return;
	node_apagar(&(*x)->esq);
	node_apagar(&(*x)->dir);
	lista_apagar(&(*x)->lista);
	free((*x)->chave);
	free(*x);
	*x = NULL;
}

static bool vermelho(NODE *x) {
	if (x == NULL) return false;
	return (x->cor == VERMELHO);
}

static void alterar_cor(NODE *x, int cor) {
	if (x != NULL && x->cor != cor) {
		x->cor = cor;
		metric_recores++;
	}
}

static NODE *rotacao_direita(NODE *x) {
	if (x == NULL || x->esq == NULL) return NULL;
	metric_rotacoes++;
	NODE *A = x;
	NODE *B = x->esq;
	NODE *T = x->esq->dir;

	B->dir = A;
	A->esq = T;

	alterar_cor(B, A->cor);
	alterar_cor(A, VERMELHO);
	return B;
}

static NODE *rotacao_esquerda(NODE *x) {
	if (x == NULL || x->dir == NULL) return NULL;
	metric_rotacoes++;
	NODE *A = x;
	NODE *B = x->dir;
	NODE *T = x->dir->esq;

	B->esq = A;
	A->dir = T;

	alterar_cor(B, A->cor);
	alterar_cor(A, VERMELHO);
	return B;
}

static void inverter_cores(NODE *h) {
	if (h == NULL) return;
	alterar_cor(h, !h->cor);
	if (h->esq != NULL) alterar_cor(h->esq, !h->esq->cor);
	if (h->dir != NULL) alterar_cor(h->dir, !h->dir->cor);
}

static NODE *node_inserir(NODE *raiz, const char *chave, long long offset, bool *ok) {
	if (raiz == NULL) {
		NODE *novo = node_criar(chave, offset, VERMELHO);
		if (novo == NULL) *ok = false;
		return novo;
	}

	int cmp = comparar_chaves(chave, raiz->chave);
	if (cmp < 0) {
		raiz->esq = node_inserir(raiz->esq, chave, offset, ok);
	} else if (cmp > 0) {
		raiz->dir = node_inserir(raiz->dir, chave, offset, ok);
	} else {
		*ok = lista_inserir(raiz->lista, offset);
		return raiz;
	}

	if (!(*ok)) return raiz;

	if (!vermelho(raiz->esq) && vermelho(raiz->dir)) {
		raiz = rotacao_esquerda(raiz);
	}
	if (vermelho(raiz->esq) && vermelho(raiz->esq->esq)) {
		raiz = rotacao_direita(raiz);
	}
	if (vermelho(raiz->esq) && vermelho(raiz->dir)) {
		inverter_cores(raiz);
	}

	return raiz;
}

static int max(int a, int b) {
	return (a > b) ? a : b;
}

static int node_altura(NODE *x) {
	if (x == NULL) return -1;
	int alt_esq = 1 + node_altura(x->esq);
	int alt_dir = 1 + node_altura(x->dir);
	return max(alt_esq, alt_dir);
}

static int num_nodes(NODE *x) {
	if (x == NULL) return 0;
	return 1 + num_nodes(x->esq) + num_nodes(x->dir);
}

static void node_salvar(NODE *x, FILE *f) {
	if (x == NULL) {
		fprintf(f, "{NULL}\n");
		return;
	}
	fprintf(f, "{[%s]:", x->chave);
	lista_salvar_indice(x->lista, f);
	fprintf(f, ":%c}\n", x->cor == VERMELHO ? 'V' : 'P');
	node_salvar(x->esq, f);
	node_salvar(x->dir, f);
}

static NODE *node_carregar(FILE *f) {
	int c = fgetc(f);
	while (isspace(c)) c = fgetc(f);
	if (c != '{') return NULL;

	c = fgetc(f);
	if (c == 'N') {
		if (fgetc(f) != 'U' || fgetc(f) != 'L' ||
		    fgetc(f) != 'L' || fgetc(f) != '}') return NULL;
		return NULL;
	}
	if (c != '[') return NULL;

	char chave[1024];
	if (fscanf(f, "%1023[^]]]:", chave) != 1) return NULL;

	NODE *novo = (NODE *)malloc(sizeof(NODE));
	if (novo == NULL) return NULL;

	novo->chave = duplicar_str(chave);
	novo->lista = lista_carregar_indice(f);
	if (novo->chave == NULL || novo->lista == NULL) {
		free(novo->chave);
		lista_apagar(&novo->lista);
		free(novo);
		return NULL;
	}

	// cor do no: ":V" (vermelho) ou ":P" (preto)
	novo->cor = PRETO;
	c = fgetc(f);
	if (c == ':') {
		c = fgetc(f);
		novo->cor = (c == 'V') ? VERMELHO : PRETO;
		c = fgetc(f);
	}
	while (c != EOF && c != '}') c = fgetc(f);

	novo->esq = node_carregar(f);
	novo->dir = node_carregar(f);
	return novo;
}

// funcoes da interface principal

RN *rn_criar(const char *criterio) {
	if (criterio == NULL) return NULL;
	RN *nova = (RN *)malloc(sizeof(RN));
	if (nova == NULL) return NULL;

	nova->criterio = duplicar_str(criterio);
	if (nova->criterio == NULL) {
		free(nova);
		return NULL;
	}
	nova->raiz = NULL;
	return nova;
}

void rn_apagar(RN **x) {
	if (x == NULL || *x == NULL) return;
	node_apagar(&(*x)->raiz);
	free((*x)->criterio);
	free(*x);
	*x = NULL;
}

bool rn_inserir(RN *x, const char *chave, long long offset) {
	if (x == NULL || chave == NULL || offset < 0) return false;
	bool ok = true;
	x->raiz = node_inserir(x->raiz, chave, offset, &ok);
	alterar_cor(x->raiz, PRETO);
	return ok;
}

LISTA *rn_busca(RN *x, const char *chave) {
	if (x == NULL || chave == NULL) return NULL;
	NODE *caminhante = x->raiz;
	while (caminhante != NULL) {
		int cmp = comparar_chaves(chave, caminhante->chave);
		if (cmp < 0) {
			caminhante = caminhante->esq;
		} else if (cmp > 0) {
			caminhante = caminhante->dir;
		} else {
			return caminhante->lista;
		}
	}
	return NULL;
}

int rn_altura(RN *x) {
	if (x == NULL) return -1;
	return node_altura(x->raiz);
}

int rn_num_chaves(RN *x) {
	if (x == NULL) return -1;
	return num_nodes(x->raiz);
}

long long rn_comparacoes(void) {
	return metric_comparacoes;
}

long long rn_rotacoes(void) {
	return metric_rotacoes;
}

long long rn_recores(void) {
	return metric_recores;
}

void rn_reset_metricas(void) {
	metric_comparacoes = metric_rotacoes = metric_recores = 0;
}

bool rn_salvar_indice(RN *x, FILE *f) {
	if (x == NULL || f == NULL) return false;

	const char *tipo_str = "INDEFINIDO";
	if (x->raiz != NULL) {
		tipo_str = eh_numero(x->raiz->chave, NULL) ? "NUMERICO" : "STRING";
	}

	fprintf(f, "Árvore: [RUBRO_NEGRA]\n");
	fprintf(f, "Tipo da chave: [%s]\n", tipo_str);
	fprintf(f, "Criterio: [%s]\n", x->criterio);
	node_salvar(x->raiz, f);
	fprintf(f, "FIM\n");

	return ferror(f) == 0;
}

RN *rn_recuperar_indice(FILE *f) {
	if (f == NULL) return NULL;

	char linha[1024];
	char criterio[512] = "";

	while (fgets(linha, sizeof(linha), f) != NULL) {
		linha[strcspn(linha, "\r\n")] = '\0';
		if (sscanf(linha, "Criterio: [%511[^]]]", criterio) == 1) {
			break;
		}
	}

	if (criterio[0] == '\0') return NULL;

	RN *nova = rn_criar(criterio);
	if (nova == NULL) return NULL;

	nova->raiz = node_carregar(f);
	if (fgets(linha, sizeof(linha), f) == NULL) {
		rn_apagar(&nova);
		return NULL;
	}

	return nova;
}
