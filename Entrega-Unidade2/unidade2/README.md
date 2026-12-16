# Unidade 2 • Multiplicação de matrizes em Linux

[Relatório em PDF](Relatorio-Unidade2.pdf) · [Relatório em Markdown](Relatorio-Unidade2.md) · [Resultados](resultados/)

Foram 35 medições por configuração, totalizando 280 tempos de cálculo. As médias e os intervalos de confiança de 95% estão nos resumos de cada ensaio.

| Ambiente | Ordem | Versões | Dados | Estatísticas |
| --- | ---: | --- | --- | --- |
| Notebook Linux | 1.000 | Sequencial, cache, OpenMP | [Tempos](resultados/20261216-165222-524430-local-1000/tempos.csv) | [Resumo](resultados/20261216-165222-524430-local-1000/resumo.csv) |
| Notebook Linux | 2.000 | Sequencial, cache, OpenMP | [Tempos](resultados/20261216-165300-512983-local-2000/tempos.csv) | [Resumo](resultados/20261216-165300-512983-local-2000/resumo.csv) |
| Três VMs Linux | 1.000 | Sequencial em mpi1, Open MPI em mpi1, mpi2 e mpi3 | [Tempos](resultados/20261216-204220-787047-mpi-1000/tempos.csv) | [Resumo](resultados/20261216-204220-787047-mpi-1000/resumo.csv) |

Cada ganho usa a referência sequencial do próprio ambiente. A pasta [nos](resultados/20261216-204220-787047-mpi-1000/nos/) registra os três hospedeiros virtuais no mesmo computador físico. Os endereços da rede privada foram omitidos nos arquivos de especificações.

A pasta unidade2 fica na raiz do repositório Projeto_Implementacao_Produto_Interno, ao lado de src e maquinas. Os comandos abaixo partem da raiz. A primeira unidade continua intacta. O Makefile desta pasta chama o da raiz para compilar bin/matmul_o3 a partir de src/matmul.c. Esse executável é a referência para validar as três variações.

## 1. Conferir a instalação

Use Linux, Python 3.8 ou mais recente, GCC, make e Open MPI com o cabeçalho de desenvolvimento. No Ubuntu, se necessário, execute sudo apt install build-essential python3 openmpi-bin libopenmpi-dev.

```bash
make -C unidade2 verificar
```

Esse comando gera A de 101 × 79 e B de 79 × 91. A matriz C deve medir 101 × 91. O teste cobre blocos incompletos e divisão de 101 linhas entre três processos. A saída deve terminar com “VERIFICAÇÃO CONCLUÍDA. MPI testado apenas localmente.” Se falhar, confira o primeiro erro no terminal.

## 2. Medir no computador principal

```bash
make -C unidade2 local N=1000 THREADS=4
```

Esse exemplo mede a referência, a versão com blocos e o OpenMP. Altere N para outras ordens, por exemplo 512 ou 2000. Escolha os mesmos tamanhos para MPI. Cada execução cria uma pasta com data e hora em unidade2/resultados. O script salva tempos.csv com todas as rodadas, resumo.csv com as médias e intervalos, a configuração da cache e especificações do computador principal. É possível abrir os CSVs no LibreOffice Calc selecionando vírgula como separador e um idioma que use ponto decimal. A pasta anterior de especificações pode ser mantida como registro adicional.

## 3. Medir em três hospedeiros

Prepare três computadores ou VMs Linux com nomes distintos, conectividade e acesso remoto autorizado via SSH entre os nós. Usem versões compatíveis do Open MPI e o mesmo caminho absoluto do projeto em cada máquina. Compile com make -C unidade2 matmul_mpi em cada uma. O nó principal deve ser o primeiro no arquivo e o processo 0 deve conseguir acessar os arquivos temporários locais. Registre também as configurações dos dois nós adicionais, a rede e se as VMs compartilham hardware.

No computador principal, copie unidade2/hosts.exemplo para unidade2/hosts.txt. Substitua no1, no2 e no3 pelos nomes ou IPs reais. Mantenha slots=1 em cada linha. Confira primeiro se aparecem três máquinas distintas.

```bash
mpirun --hostfile unidade2/hosts.txt --map-by ppr:1:node -np 3 hostname
make -C unidade2 mpi N=1000
```

A etapa mpi mede o original e o MPI em 35 rodadas cada. Ela verifica os nomes informados pelos três processos em cada rodada e interrompe se forem repetidos. Confira a coluna hosts_mpi. Os nomes ajudam a documentar a distribuição. Use contas de usuário sem privilégios de administrador. Nunca inclua chaves privadas no repositório.

## Como ler o código

- **matmul_u2.c** preserva o formato do projeto. Cada arquivo tem dois uint64_t nativos (linhas, colunas) e os valores float por linhas. A memória é alinhada em 64 bytes. O cronômetro CLOCK_MONOTONIC separa a entrada e saída do cálculo. C começa zerada. Apenas o processo 0 lê e escreve arquivos no MPI.
- **configurar.py** é chamado pelo Makefile antes do compilador. Obtém a L1 de dados local e gera cache.h. O lado b deve satisfazer 3 × b² × sizeof(float) ≤ 0,75 × L1. Arredondamos o lado para baixo em múltiplos de oito quando possível. Para 32 KiB, b = 40. Os três blocos ocupam 19.200 bytes. A margem é uma escolha experimental.
- **calculos.h** tem os laços i, k, j e a versão por blocos ii, jj, kk. Os limites usam o menor valor entre o fim do bloco e o fim da matriz para incluir as sobras.
- **OpenMP** distribui as linhas de C com parallel for. schedule(static) é adequado porque cada linha demanda o mesmo número de operações. default(none) exige explicitar os dados compartilhados. A e B são lidas e cada linha de C tem um único escritor. Os índices internos e o fator a são locais. Só a iteração i = 0 registra o número efetivo de threads. O script confere esse número.
- **Open MPI** divide M por p e dá uma linha extra aos primeiros M % p processos. Scatterv reparte A, Bcast replica B, cada processo calcula as linhas locais e Gatherv reúne C. Os deslocamentos de A usam K elementos por linha e os de C usam N. A medição começa após a barreira e inclui as três operações de comunicação de matrizes e o cálculo. Reduce com MPI_MAX seleciona a maior duração. A inicialização do MPI, comunicação das dimensões, redução de tempos e E/S ficam fora do tempo de cálculo. A criação da equipe OpenMP ocorre dentro do tempo da versão OpenMP.

## Como interpretar os resultados

O script medir.py usa sequências pseudoaleatórias fixas de valores inteiros entre –3 e 3 armazenados como float. Isso permite comparar exatamente os resultados binários, inclusive o cabeçalho. A verificação usa SHA-256 fora do trecho cronometrado. Para cada tamanho, um teste inicial descartado fornece a referência. Em seguida, a ordem das versões varia entre as 35 rodadas. Cada medida inicia um novo processo. As matrizes temporárias são removidas ao final.

O resumo usa o tempo de cálculo em segundos. IC de 95% da média = média ± 2,03224 × desvio padrão amostral / √35, com 34 graus de liberdade. O nível de 95% é uma escolha do experimento. Speedup = tempo médio do original / tempo médio da variação. Um valor abaixo de 1 indica que a variação levou mais tempo. Compare os mesmos tamanhos e registre oscilações, carga da máquina e limites de independência das medições. O original imprime seis casas decimais em segundos. Evite tirar conclusões com entradas minúsculas. Não atribua toda diferença à comunicação sem medi-la separadamente.

Para executar manualmente com arquivos próprios, use na raiz:

```bash
bin/matmul_o3 A.bin B.bin C_original.bin
unidade2/matmul_local cache A.bin B.bin C_cache.bin
OMP_NUM_THREADS=4 unidade2/matmul_local omp A.bin B.bin C_omp.bin
mpirun --hostfile unidade2/hosts.txt --map-by ppr:1:node -np 3 "$PWD/unidade2/matmul_mpi" A.bin B.bin C_mpi.bin
```

Use nomes de saída novos. Para entradas decimais pode ser necessário comparar os números com tolerância apropriada.
