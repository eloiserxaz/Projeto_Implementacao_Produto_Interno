# Multiplicação de matrizes em C

Computação Paralela e Distribuída · Grupo 12 · UERN

Relatório da 2ª unidade   •   16 de dezembro de 2026

Anna Letícia do Nascimento Soares, Vitória Eloise e Gustavo de Morais

## Resultados nos dois ambientes

No notebook, o OpenMP com quatro threads foi o mais rápido nas duas ordens. Na ordem 2.000, a média caiu de 4,025 s para 0,444 s. A blocagem levou 0,782 s.

Nas três máquinas virtuais, o Open MPI reduziu a média de 30,847 s para 4,349 s em N = 1.000. Cada ambiente teve sua própria referência sequencial. As 280 medições passaram na validação.

**Tempos no notebook**

| Ordem | Versão | Média (s) | IC de 95% (s) | Ganho | Queda |
| --- | --- | --- | --- | --- | --- |
| 1.000 | Sequencial | 0,527414 | 0,512212 a 0,542617 | 1,000× | 0,0% |
| 1.000 | Cache | 0,113109 | 0,107605 a 0,118612 | 4,663× | 78,6% |
| 1.000 | OpenMP | 0,050142 | 0,046555 a 0,053730 | 10,518× | 90,5% |
| 2.000 | Sequencial | 4,024548 | 3,962034 a 4,087063 | 1,000× | 0,0% |
| 2.000 | Cache | 0,781895 | 0,765330 a 0,798460 | 5,147× | 80,6% |
| 2.000 | OpenMP | 0,444154 | 0,428036 a 0,460273 | 9,061× | 89,0% |

Ganho = média sequencial / média da versão. Queda = redução percentual do tempo. Médias e intervalos recalculados com os 35 tempos individuais de cada configuração, sem exclusões.

## Experimentos no notebook

A mesma multiplicação C = AB foi executada em Linux no computador leticia-laptop. Cada elemento de C corresponde ao produto interno de uma linha de A com uma coluna de B.

### Ambiente e controle experimental

O notebook usa um AMD Ryzen 5 7535HS com 6 núcleos e 12 processadores lógicos. O Linux 7.0.0-44-generic x86_64 registrou 6,9 GiB de RAM total. As seis caches L1 de dados somam 192 KiB. A CPU possui 3 MiB de L2 no total e 16 MiB de L3. O ambiente usa GCC 13.3.0 e Open MPI 4.1.6.

O grupo usou o executável matmul_o3 da primeira unidade como referência. O GCC compilou a referência e as variações locais com -O3. As variações locais usam também -fopenmp. As matrizes são vetores contíguos de float organizados por linhas, com memória alinhada em 64 bytes.

O programa gera entradas determinísticas com valores inteiros entre −3 e 3. A seleção permite verificar os resultados dessas ordens com igualdade exata. A conferência inclui as dimensões e o SHA-256 do arquivo binário de saída. O teste preliminar multiplicou uma matriz 101 × 79 por outra 79 × 91 e também cobriu blocos incompletos.

Para cada ordem, o script fez uma execução inicial de cada versão e excluiu esse aquecimento. Em seguida, variou a ordem das versões a cada uma das 35 rodadas. O relógio monotônico mediu o cálculo com C previamente zerada. A leitura, a escrita e a verificação ficaram fora da medição.

### Blocos de cache de 40 × 40

Durante a compilação, configurar.py detectou 32.768 bytes de cache L1 de dados e gerou cache.h. O cálculo reserva 25% da L1 e estima o espaço ocupado por três blocos de lado b, um de cada matriz. Para float de quatro bytes, o limite é 3 × b² × 4 ≤ 24.576 bytes.

O maior lado inteiro dentro desse limite é 45. O arredondamento para baixo em múltiplos de oito resulta em 40. Os três blocos ocupam 19.200 bytes. Os laços externos percorrem os blocos e os internos preservam a ordem i, k, j. Essa organização favorece o reúso de dados antes que saiam da cache.

### Divisão das linhas com OpenMP

```c
#pragma omp parallel for default(none) \
    shared(M,K,N,A,B,C,equipe) schedule(static)
```

A diretiva parallel for reparte as linhas de C entre as quatro threads. O escalonamento estático distribui um trabalho regular, pois todas as linhas exigem a mesma quantidade de operações. Cada thread escreve em linhas exclusivas e acessa A e B apenas para leitura.

A cláusula default(none) exige explicitar o compartilhamento. Os índices internos e o fator da multiplicação são locais. Só a iteração i = 0 registra o tamanho da equipe. O script confirma que quatro threads participaram. A medição inclui a entrada e a saída da região paralela.

## Variação nos testes locais

O OpenMP teve a menor média e a maior dispersão relativa nas duas ordens. Para comparar as oscilações, usamos a mediana de cada versão como referência.

### Dispersão dos tempos de cálculo

| Ordem | Versão | Mín. (s) | Mediana (s) | Máx. (s) | Desvio (s) | CV |
| --- | --- | --- | --- | --- | --- | --- |
| 1.000 | Sequencial | 0,4769 | 0,5204 | 0,6261 | 0,0443 | 8,39% |
| 1.000 | Cache | 0,0899 | 0,1123 | 0,1407 | 0,0160 | 14,16% |
| 1.000 | OpenMP | 0,0353 | 0,0502 | 0,0740 | 0,0104 | 20,83% |
| 2.000 | Sequencial | 3,9274 | 3,9832 | 4,8344 | 0,1820 | 4,52% |
| 2.000 | Cache | 0,7614 | 0,7723 | 1,0536 | 0,0482 | 6,17% |
| 2.000 | OpenMP | 0,4263 | 0,4317 | 0,7021 | 0,0469 | 10,56% |

O coeficiente de variação (CV) divide o desvio padrão amostral pela média. Na versão OpenMP, o CV caiu de 20,83% para 10,56% quando a ordem dobrou. O tempo absoluto, porém, aumentou.

### Ordem 2.000 • diferença em relação à mediana

Na rodada 34, os tempos chegaram a 4,633 s na referência, 1,054 s na blocagem e 0,702 s no OpenMP. Na rodada 35, o sequencial atingiu 4,834 s. O registro indica uma desaceleração simultânea na rodada 34, mas não identifica a causa.

Mantivemos todas as rodadas. A ordem de desempenho também se mantém pelas medianas. Em 2.000 × 2.000, a razão entre as medianas sequencial e OpenMP é de 9,23×, próxima à razão de 9,06× entre as médias.

## Open MPI em três hospedeiros

Para N = 1.000, a média caiu de 30,847 s na referência sequencial em mpi1 para 4,349 s com três processos. A redução de 85,9% já inclui o tempo de comunicação das matrizes.

### Ambiente virtual e divisão do trabalho

O experimento usou três máquinas virtuais Ubuntu 24.04.5 LTS em uma rede privada. O QEMU 10.2.1 operou em modo TCG no WSL 2 de um único computador Windows. Cada máquina recebeu 1 vCPU e 1.024 MiB de RAM. As três usaram GCC 13.3.0 e Open MPI 4.1.6.

Os registros de inicialização têm três assinaturas distintas. Em todas as 35 rodadas, o campo hosts_mpi confirmou um processo por máquina. Como 1.000 dividido por três deixa resto 1, o processo 0 recebeu uma linha extra.

| Hospedeiro | Processo | Linhas de A e C¹ | Total | Função |
| --- | --- | --- | --- | --- |
| mpi1 | 0 | 1 a 334 | 334 | Coordena e calcula |
| mpi2 | 1 | 335 a 667 | 333 | Calcula |
| mpi3 | 2 | 668 a 1.000 | 333 | Calcula |

¹ Linhas numeradas a partir de 1. Cada processo recebe uma cópia completa de B.

Após a barreira inicial, MPI_Scatterv distribui as linhas de A e MPI_Bcast replica B. Cada processo calcula sua parte de C na ordem i, k, j. MPI_Gatherv reúne as linhas em mpi1. O uso de contagens variáveis permite dividir a matriz mesmo quando a ordem não é múltipla de três.

MPI_Reduce com MPI_MAX seleciona a maior duração entre os três processos. A medição começa antes de MPI_Scatterv e termina após MPI_Gatherv. A criação dos processos, a leitura, a escrita e a própria redução dos tempos ficam fora do intervalo.

As duas máquinas remotas recebem, juntas, 666 linhas de A e duas cópias de B. Elas devolvem 666 linhas de C. Isso representa 13,328 MB de dados por rodada, considerando quatro bytes por elemento. A estimativa exclui o tráfego de controle e os cabeçalhos de rede.

### Tempos de cálculo e comunicação

| Versão | Média (s) | Desvio (s) | IC de 95% (s) | Ganho | CV |
| --- | --- | --- | --- | --- | --- |
| Seq. em mpi1 | 30,847070 | 0,431101 | 30,698981 a 30,995158 | 1,000× | 1,40% |
| Open MPI | 4,348528 | 0,093735 | 4,316329 a 4,380727 | 7,094× | 2,16% |

A mediana foi de 30,797 s na referência e de 4,348 s no Open MPI. O maior tempo do MPI (4,598 s) ficou abaixo do menor tempo sequencial (30,394 s). Os dados não separam o custo de cada operação de comunicação.

## Interpretação e conclusões

A blocagem acelerou o cálculo com uma única thread. O OpenMP registrou as menores médias no notebook. No ambiente virtual, o Open MPI manteve a vantagem mesmo incluindo a distribuição e a coleta das matrizes.

### O que mudou com o tamanho das matrizes

Dobrar a ordem multiplica por oito o número de atualizações do algoritmo cúbico. Entre 1.000 e 2.000, a média sequencial aumentou 7,63 vezes, a versão com blocos aumentou 6,91 vezes e a versão OpenMP aumentou 8,86 vezes.

O ganho da blocagem passou de 4,663× para 5,147×, comportamento compatível com maior reúso dos dados. Sem contadores de falhas de cache, não é possível quantificar esse efeito. A vantagem do OpenMP sobre a blocagem caiu de 2,26× para 1,76×. O ensaio MPI cobre apenas a ordem 1.000.

### O que os ganhos de desempenho permitem concluir

Os ganhos de 10,518× e 9,061× no OpenMP e de 7,094× no Open MPI comparam cada variante com o executável matmul_o3. Esses valores incluem diferenças entre programas. A organização dos laços, o código gerado pelo compilador e o uso da memória podem influenciar os tempos.

A referência de ordem 1.000 levou 0,527 s no notebook e 30,847 s em mpi1. A emulação TCG e o compartilhamento do computador físico fazem parte do segundo cenário. Os ensaios não permitem classificar OpenMP e Open MPI por velocidade em condições equivalentes.

Para isolar o efeito de aumentar o paralelismo, seria preciso testar a mesma implementação OpenMP com uma e quatro threads e a mesma implementação MPI com um e três processos. A razão entre as médias atuais não mede a eficiência de cada núcleo.

### Método estatístico e validação

Cada configuração teve um aquecimento e 35 medições válidas. Para a média, calculamos o intervalo bilateral de 95% pela distribuição t de Student com 34 graus de liberdade. A margem é 2,03224 × s / √35, em que s é o desvio padrão amostral. O cálculo pressupõe observações aproximadamente independentes. A oscilação nas rodadas finais da ordem 2.000 limita essa interpretação.

Recalculamos os resultados dos arquivos tempos.csv e reproduzimos as oito linhas de resumo.csv dos três ensaios. Cada série contém as rodadas 1 a 35, sem duplicação. Uma verificação independente em NumPy regenerou as entradas com sementes 42 e 2026 e reproduziu os hashes SHA-256 das duas ordens. As saídas de referência para N = 1.000 coincidiram nos dois ambientes.

### Fontes e uso de inteligência artificial generativa

A equipe executou os testes em Linux e reuniu os dados em Resultados-Leticia.zip e Resultados-OpenMPI-20261216-204220-1000.zip. O ChatGPT auxiliou na interpretação do roteiro, na adaptação do código C, na automação das execuções, na conferência estatística e na preparação dos gráficos e do texto.

[Repositório do grupo](https://github.com/eloiserxaz/Projeto_Implementacao_Produto_Interno)
