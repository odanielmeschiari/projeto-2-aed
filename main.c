#define _POSIX_C_SOURCE 200809L

#include "arvore.h"
#include "item.h"
#include "consulta.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>

// converte diferenca de clocks para milissegundos
static double ms(clock_t inicio, clock_t fim) {
    return 1000.0 * (double)(fim - inicio) / CLOCKS_PER_SEC;
}

// devolve o valor que vem depois da primeira ocorrencia do argumento
static const char *obter_arg(int argc, char **argv, const char *nome) {
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], nome))
            return argv[i + 1];
    }
    return NULL;
}

// conta quantas vezes o argumento aparece (para --index repetido)
static int contar_args(int argc, char **argv, const char *nome) {
    int total = 0;
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], nome))
            total++;
    }
    return total;
}

// guarda o valor de cada ocorrencia do argumento no vetor destino
static void coletar_args(int argc, char **argv, const char *nome, const char **destino) {
    int j = 0;
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], nome))
            destino[j++] = argv[i + 1];
    }
}

// vetor dinamico de offsets
typedef struct {
    long long *dados;
    size_t n;
    size_t cap;
} OFFSETS;

// verifica se o offset ja esta no vetor
static int offsets_contem(const OFFSETS *v, long long x) {
    for (size_t i = 0; i < v->n; i++) {
        if (v->dados[i] == x)
            return 1;
    }
    return 0;
}

// adiciona offset no fim, dobrando a capacidade quando precisa
static int offsets_adicionar(OFFSETS *v, long long x) {
    if (v->n == v->cap) {
        size_t nova_cap = v->cap ? 2 * v->cap : 128;
        long long *novo = realloc(v->dados, nova_cap * sizeof(long long));
        if (!novo)
            return 0;
        v->dados = novo;
        v->cap = nova_cap;
    }
    v->dados[v->n++] = x;
    return 1;
}

// imprime as metricas da construcao do indice
static void imprimir_resumo_indexacao(int ok, const char *tipo, const char *chave, long long registros, void *arvore, double build_ms, double save_ms) {
    printf("STATUS=%s\n"
           "TREE=%s\n"
           "KEY=%s\n"
           "INPUT_RECORDS=%lld\n"
           "INDEXED_RECORDS=%lld\n"
           "DISTINCT_KEYS=%d\n"
           "TREE_HEIGHT=%d\n"
           "INSERT_COMPARISONS=%lld\n"
           "ROTATIONS=%lld\n"
           "RECOLORS=%lld\n"
           "BUILD_MS=%.3f\n"
           "SAVE_INDEX_MS=%.3f\n",
           ok ? "OK" : "ERROR", tipo, chave, registros, registros,
           arvore_num_chaves(tipo, arvore), arvore_altura(tipo, arvore),
           arvore_comparacoes(tipo), arvore_rotacoes(tipo), arvore_recores(tipo),
           build_ms, save_ms);
}

// escreve no arquivo de indice os dados que validam a origem dele
static void escrever_cabecalho_indice(FILE *out, const char *input, const char *tipo, const char *chave) {
    struct stat st;

    fprintf(out, "DATA=%s\n", input);
    // tamanho e data de modificacao servem para detectar arquivo alterado
    if (!stat(input, &st)) {
        fprintf(out, "SIZE=%lld\nMTIME=%lld\n",
                (long long)st.st_size, (long long)st.st_mtime);
    }
    fprintf(out, "TREE=%s\nKEY=%s\n", tipo, chave);
}

// le o csv linha a linha e insere cada registro na arvore
static int construir_arvore(FILE *data, const char *header, const char *tipo, const char *chave, void *arvore, long long limite, long long *total) {
    char *linha = NULL;
    size_t cap = 0;
    // offset da primeira linha de dados (logo apos o cabecalho)
    long long offset = ftello(data);
    long long count = 0;
    int ok = 1;

    while (getline(&linha, &cap, data) >= 0) {
        // para ao atingir o limite informado
        if (limite > 0 && count >= limite)
            break;

        ITEM *item = item_criar(linha, header, chave, offset);
        if (!item) {
            fprintf(stderr, "Coluna/registro inválido: %s\n", chave);
            ok = 0;
            break;
        }

        // guarda na arvore o valor da chave e a posicao da linha no arquivo
        int inserido = arvore_inserir(tipo, arvore, item_get_valor(item), offset);
        item_apagar(&item);
        if (!inserido) {
            ok = 0;
            break;
        }

        // proxima linha comeca onde a leitura parou
        offset = ftello(data);
        count++;
    }

    free(linha);
    *total = count;
    return ok;
}

// modo index: constroi a arvore e salva o indice em arquivo
static int modo_indexacao(int argc, char **argv, const char *input, FILE *data, const char *header) {
    const char *tipo   = obter_arg(argc, argv, "--tree");
    const char *chave  = obter_arg(argc, argv, "--key");
    const char *indice = obter_arg(argc, argv, "--index");
    const char *lim    = obter_arg(argc, argv, "--limit");

    if (!tipo || !chave || !indice) {
        fprintf(stderr, "Modo index exige --tree, --key e --index\n");
        return 2;
    }

    void *arvore = arvore_criar(tipo, chave);
    if (!arvore)
        return 2;

    long long limite = lim ? atoll(lim) : 0;
    long long registros = 0;

    // zera contadores para medir so esta execucao
    arvore_reset_metricas(tipo);

    // etapa 1: construcao da arvore
    clock_t build_ini = clock();
    int ok = construir_arvore(data, header, tipo, chave, arvore, limite, &registros);
    clock_t build_fim = clock();

    if (!ok) {
        arvore_apagar(tipo, &arvore);
        return 1;
    }

    FILE *out = fopen(indice, "w");
    if (!out) {
        perror(indice);
        arvore_apagar(tipo, &arvore);
        return 1;
    }

    escrever_cabecalho_indice(out, input, tipo, chave);

    // etapa 2: gravacao da arvore em disco
    clock_t save_ini = clock();
    ok = arvore_salvar_indice(tipo, arvore, out);
    fclose(out);
    clock_t save_fim = clock();

    imprimir_resumo_indexacao(ok, tipo, chave, registros, arvore,
                              ms(build_ini, build_fim), ms(save_ini, save_fim));

    arvore_apagar(tipo, &arvore);
    return ok ? 0 : 1;
}

// indice carregado na memoria
typedef struct {
    char *tipo;
    char *chave;
    void *arvore;
} Indice;

// carrega um indice do disco e confere se bate com o arquivo de dados
static int carregar_indice(const char *caminho, const char *input, Indice *idx) {
    FILE *f = fopen(caminho, "r");
    if (!f) {
        perror(caminho);
        return 0;
    }

    char linha[2048];
    char arquivo[2048];
    char tipo[80];
    char chave[512];
    long long tam_salvo = -1;
    long long mtime_salvo = -1;
    struct stat st;

    // linha DATA (confere também se o índice é deste caminho de entrada)
    if (!fgets(linha, sizeof linha, f) ||
        sscanf(linha, "DATA=%2047[^\r\n]", arquivo) != 1 ||
        strcmp(arquivo, input) != 0) {
        fprintf(stderr, "Índice inválido\n");
        fclose(f);
        return 0;
    }

    if (stat(input, &st)) {
        fclose(f);
        return 0;
    }

    // linhas SIZE e MTIME
    if (!fgets(linha, sizeof linha, f) || sscanf(linha, "SIZE=%lld", &tam_salvo) != 1) {
        fclose(f);
        return 0;
    }
    if (!fgets(linha, sizeof linha, f) || sscanf(linha, "MTIME=%lld", &mtime_salvo) != 1) {
        fclose(f);
        return 0;
    }

    // recusa indice feito para outra versao do arquivo
    if (tam_salvo != (long long)st.st_size || mtime_salvo != (long long)st.st_mtime) {
        fprintf(stderr, "Índice incompatível com arquivo de dados\n");
        fclose(f);
        return 0;
    }

    // linhas TREE e KEY
    if (!fgets(linha, sizeof linha, f) || sscanf(linha, "TREE=%79s", tipo) != 1) {
        fclose(f);
        return 0;
    }
    if (!fgets(linha, sizeof linha, f) || sscanf(linha, "KEY=%511s", chave) != 1) {
        fclose(f);
        return 0;
    }

    idx->tipo = strdup(tipo);
    idx->chave = strdup(chave);
    if (!idx->tipo || !idx->chave) {
        fclose(f);
        free(idx->tipo);
        free(idx->chave);
        idx->tipo = NULL;
        idx->chave = NULL;
        return 0;
    }
    // o restante do arquivo e a propria arvore
    idx->arvore = arvore_recuperar_indice(tipo, f);
    fclose(f);

    if (!idx->arvore) {
        fprintf(stderr, "Falha ao carregar índice\n");
        return 0;
    }
    return 1;
}

// libera arvores e strings de todos os indices
static void liberar_indices(Indice *indices, int n) {
    for (int i = 0; i < n; i++) {
        if (indices[i].arvore)
            arvore_apagar(indices[i].tipo, &indices[i].arvore);
        free(indices[i].tipo);
        free(indices[i].chave);
    }
    free(indices);
}

// processa o arquivo de consulta e junta os offsets encontrados
static int executar_consultas(FILE *q, const char *header, Indice *indices, int ni, OFFSETS *offsets, long long *chaves_consultadas, long long *casados) {
    char *linha = NULL;
    size_t cap = 0;

    while (getline(&linha, &cap, q) >= 0) {
        CONSULTA *c = consulta_criar(linha, header);
        // pula linhas invalidas
        if (!c)
            continue;

        (*chaves_consultadas)++;

        int indice_encontrado = 0;
        for (int i = 0; i < ni; i++) {
            // so usa indice cuja chave e a mesma do campo consultado
            if (strcmp(indices[i].chave, consulta_get_campo(c)) != 0)
                continue;
            indice_encontrado = 1;

            LISTA *resultado = arvore_busca(indices[i].tipo, indices[i].arvore,
                                            consulta_get_valor(c));
            if (resultado) {
                long long tam = lista_tamanho(resultado);
                for (long long k = 0; k < tam; k++) {
                    long long off = lista_get_offset(resultado, k);
                    (*casados)++;
                    // evita escrever o mesmo registro duas vezes
                    if (!offsets_contem(offsets, off) &&
                        !offsets_adicionar(offsets, off)) {
                        consulta_apagar(&c);
                        free(linha);
                        return 0;
                    }
                }
            }
            // para no primeiro indice que serve
            break;
        }

        if (!indice_encontrado) {
            fprintf(stderr, "Nenhum índice fornecido para a coluna '%s'\n",
                    consulta_get_campo(c));
            consulta_apagar(&c);
            free(linha);
            return -1;
        }

        consulta_apagar(&c);
    }

    free(linha);
    return 1;
}

// busca cada registro pelo offset e grava na saida, devolve tempo de escrita
static double gravar_registros(FILE *data, FILE *out, const OFFSETS *offsets,
                               double *fetch_ms) {
    double write_ms = 0.0;
    *fetch_ms = 0.0;

    for (size_t i = 0; i < offsets->n; i++) {
        // pula direto para a linha no arquivo de dados
        clock_t fetch_ini = clock();
        if (fseeko(data, (off_t)offsets->dados[i], SEEK_SET)) {
            *fetch_ms += ms(fetch_ini, clock());
            continue;
        }

        char *linha = NULL;
        size_t cap = 0;

        int leu = getline(&linha, &cap, data) >= 0;
        *fetch_ms += ms(fetch_ini, clock());
        if (leu) {
            clock_t w0 = clock();
            fwrite(linha, 1, strlen(linha), out);
            // garante quebra de linha na ultima linha do arquivo
            if (!strchr(linha, '\n'))
                fputc('\n', out);
            write_ms += ms(w0, clock());
        }
        free(linha);
    }
    return write_ms;
}

// modo search: carrega indices, executa consultas e grava os resultados
static int modo_busca(int argc, char **argv, const char *input, FILE *data, const char *header) {
    const char *consulta = obter_arg(argc, argv, "--query");
    const char *saida    = obter_arg(argc, argv, "--output");

    if (!consulta || !saida) {
        fprintf(stderr, "Modo search exige --query e --output\n");
        return 2;
    }

    // pode haver varios --index na linha de comando
    int ni = contar_args(argc, argv, "--index");
    if (ni == 0) {
        fprintf(stderr, "Informe ao menos um --index\n");
        return 2;
    }

    const char **caminhos = calloc(ni, sizeof(char *));
    Indice *indices = calloc(ni, sizeof(Indice));
    if (!caminhos || !indices) {
        free(caminhos);
        free(indices);
        fprintf(stderr, "Falha ao alocar memória para carregar índices\n");
        return 1;
    }
    coletar_args(argc, argv, "--index", caminhos);

    // etapa 1: carga dos indices
    clock_t load_ini = clock();
    for (int i = 0; i < ni; i++) {
        if (!carregar_indice(caminhos[i], input, &indices[i])) {
            liberar_indices(indices, ni);
            free(caminhos);
            return 1;
        }
    }
    clock_t load_fim = clock();
    free(caminhos);

    FILE *q = fopen(consulta, "r");
    FILE *out = fopen(saida, "wb");
    if (!q || !out) {
        perror("consulta/saída");
        if (q)   fclose(q);
        if (out) fclose(out);
        liberar_indices(indices, ni);
        return 1;
    }
    // saida comeca com o mesmo cabecalho do csv original
    fprintf(out, "%s\n", header);

    OFFSETS offsets = {0};
    long long chaves_consultadas = 0;
    long long casados = 0;

    // zera contadores para medir so a busca
    for (int i = 0; i < ni; i++)
        arvore_reset_metricas(indices[i].tipo);

    // etapa 2: busca nas arvores
    clock_t search_ini = clock();
    int consulta_ok = executar_consultas(q, header, indices, ni, &offsets,
                                         &chaves_consultadas, &casados);
    if (consulta_ok != 1) {
        if (consulta_ok == 0)
            fprintf(stderr, "Falha ao alocar memória para os offsets encontrados\n");
        free(offsets.dados);
        fclose(q);
        fclose(out);
        liberar_indices(indices, ni);
        return 1;
    }

    // soma as comparacoes de todos os indices
    long long comparacoes = 0;
    for (int i = 0; i < ni; i++) {
        int tipo_ja_contado = 0;
        for (int j = 0; j < i; j++) {
            if (strcmp(indices[i].tipo, indices[j].tipo) == 0) {
                tipo_ja_contado = 1;
                break;
            }
        }
        // Os contadores atuais pertencem ao tipo da árvore, não à instância.
        if (!tipo_ja_contado)
            comparacoes += arvore_comparacoes(indices[i].tipo);
    }
    clock_t search_fim = clock();

    // etapa 3: leitura dos registros e escrita na saida
    double tempo_leitura_ms = 0.0;
    double write_ms = gravar_registros(data, out, &offsets, &tempo_leitura_ms);

    fclose(out);
    clock_t total_fim = clock();

    printf("STATUS=OK\n"
           "INDEX_COUNT=%d\n"
           "QUERY_KEYS=%lld\n"
           "SEARCH_COMPARISONS=%lld\n"
           "MATCHED_OFFSETS=%lld\n"
           "OUTPUT_RECORDS=%zu\n"
           "LOAD_INDEX_MS=%.3f\n"
           "SEARCH_MS=%.3f\n"
           "FETCH_MS=%.3f\n"
           "WRITE_MS=%.3f\n"
           "TOTAL_MS=%.3f\n",
           ni, chaves_consultadas, comparacoes, casados, offsets.n,
           ms(load_ini, load_fim), ms(search_ini, search_fim),
           tempo_leitura_ms, write_ms, ms(load_ini, total_fim));

    free(offsets.dados);
    fclose(q);
    liberar_indices(indices, ni);
    return 0;
}

int main(int argc, char **argv) {
    const char *mode   = obter_arg(argc, argv, "--mode");
    const char *reader = obter_arg(argc, argv, "--reader");
    const char *input  = obter_arg(argc, argv, "--input");

    // argumentos obrigatorios em qualquer modo
    if (!mode || !reader || !input) {
        fprintf(stderr,
                "Uso: trabalho --mode index|search --reader nasa|enem --input arquivo "
                "[--tree abb|avl|rubro_negra --key coluna --index arquivo --limit N] "
                "[--query arquivo --output arquivo]\n");
        return 2;
    }

    FILE *data = fopen(input, "rb");
    if (!data) {
        perror(input);
        return 1;
    }

    // primeira linha do csv e o cabecalho com nomes das colunas
    char *header = NULL;
    size_t header_cap = 0;
    if (getline(&header, &header_cap, data) < 0) {
        free(header);
        fclose(data);
        return 1;
    }
    // remove quebra de linha do cabecalho
    header[strcspn(header, "\r\n")] = '\0';

    // escolhe o modo de execucao
    int status;
    if (!strcmp(mode, "index")) {
        status = modo_indexacao(argc, argv, input, data, header);
    } else if (!strcmp(mode, "search")) {
        status = modo_busca(argc, argv, input, data, header);
    } else {
        fprintf(stderr, "Modo inválido: use index ou search\n");
        status = 2;
    }

    free(header);
    fclose(data);
    return status;
}
