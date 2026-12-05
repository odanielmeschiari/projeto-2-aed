# Reprodutibilidade e exemplos executados

Este diretório contém saídas de demonstração obtidas executando o binário `trabalho`
com os índices já presentes em `indices/`. Os arquivos `.metrics` guardam a saída
NOME=VALOR do programa e os CSVs são os resultados correspondentes.

## Exemplos de busca

Os comandos abaixo reproduzem os exemplos de busca. Executar a indexação indicada
na seção seguinte antes da busca caso os índices não existam ou tenham sido
reconstruídos.

```sh
./trabalho --mode search --reader nasa \
  --input base_dados/asteroid_dataset_20251019.csv \
  --index indices/avl_year.idx \
  --query consultas/simples.txt \
  --output experimentos/exemplos/resultados/nasa_simples.csv

./trabalho --mode search --reader nasa \
  --input base_dados/asteroid_dataset_20251019.csv \
  --index indices/avl_year.idx --index indices/avl_category.idx \
  --query consultas/complexa.txt \
  --output experimentos/exemplos/resultados/nasa_complexa_avl.csv

./trabalho --mode search --reader enem \
  --input base_dados/RESULTADOS_2025.csv \
  --index indices/enem_ano.avl.idx \
  --query consultas/enem_simples.txt \
  --output experimentos/exemplos/resultados/enem_simples.csv

./trabalho --mode search --reader enem \
  --input base_dados/RESULTADOS_2025.csv \
  --index indices/enem_ano.avl.idx --index indices/enem_presenca.avl.idx \
  --query consultas/enem_complexa.txt \
  --output experimentos/exemplos/resultados/enem_complexa.csv
```

Indexação completa, conforme a interface do programa:

```sh
./trabalho --mode index --reader nasa \
  --input base_dados/asteroid_dataset_20251019.csv \
  --tree avl --key year --index indices/avl_year.idx --limit 0
./trabalho --mode index --reader nasa \
  --input base_dados/asteroid_dataset_20251019.csv \
  --tree avl --key threat_category --index indices/avl_category.idx --limit 0
./trabalho --mode index --reader enem \
  --input base_dados/RESULTADOS_2025.csv \
  --tree avl --key NU_ANO --index indices/enem_ano.avl.idx --limit 0
./trabalho --mode index --reader enem \
  --input base_dados/RESULTADOS_2025.csv \
  --tree avl --key TP_PRESENCA_CN --index indices/enem_presenca.avl.idx --limit 0
```

**Atenção:** os índices ENEM existentes foram aceitos pelo programa e produziram
saídas, mas não se deve assumir que representam a base inteira sem reconstruí-los
com `--limit 0`. As execuções ENEM abaixo são testes funcionais, não resultados
experimentais comparáveis à tabela do relatório. Reindexar o arquivo ENEM completo
pode exigir tempo e memória consideráveis.

## Validação cruzada das árvores

Foram executadas buscas simples e complexas de asteroides com ABB, AVL e rubro-negra.
Os arquivos de saída foram comparados byte a byte com `cmp`; os resultados foram
iguais nos dois tipos de busca. Os comandos e métricas individuais estão nos arquivos
`*.metrics`. Para ENEM, os índices disponíveis para esta conferência são AVL; portanto,
esta validação entre as três árvores não foi feita para essa base.

As métricas são exemplos de execução e não devem ser combinadas com as médias e os
desvios do relatório: são execuções isoladas, neste ambiente, e os tempos variam com
cache e carga do sistema.

## Dados experimentais por repetição

O repositório não contém os registros brutos das dez repetições que deram origem às
tabelas agregadas do relatório, nem a planilha/script estatístico original. Não é
possível reconstruir honestamente esses valores a partir de médias e desvios. Antes
da entrega, é necessário executar novamente o protocolo e guardar, por repetição,
os valores impressos pelo programa (`BUILD_MS`, `SEARCH_MS`, contagens etc.) em CSV;
recalcular médias, desvios, diferenças percentuais e testes t pareados a partir desses
dados. Os resultados isolados acima não substituem esse requisito.
