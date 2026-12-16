// Extensão de src/matmul.c. Mesmos cabeçalhos, ordem por linhas, float e alinhamento.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <time.h>
#include "calculos.h"
#ifdef USAR_MPI
#include <mpi.h>
#else
#include <omp.h>
#endif

static double agora(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}
static void falha(const char *mensagem) {
    fprintf(stderr, "%s\n", mensagem);
#ifdef USAR_MPI
    MPI_Abort(MPI_COMM_WORLD, 1);
#endif
    exit(1);
}
static float *alocar(size_t n) {
    void *p = NULL;
    if (posix_memalign(&p, 64, (n ? n : 1) * sizeof(float)))
        falha("Falha na alocação alinhada.");
    return p;
}
static float *ler(const char *nome, int *linhas, int *colunas) {
    FILE *arq = fopen(nome, "rb");
    uint64_t h[2];
    if (!arq || fread(h, sizeof(uint64_t), 2, arq) != 2)
        falha("Não foi possível ler o cabeçalho da matriz.");
    if (!h[0] || !h[1] || h[0] > INT_MAX / h[1])
        falha("Dimensões inválidas ou fora do limite de contagem MPI.");
    *linhas = (int)h[0];
    *colunas = (int)h[1];
    size_t n = h[0] * h[1];
    float *x = alocar(n);
    if (fread(x, sizeof(float), n, arq) != n) falha("Dados incompletos.");
    fclose(arq);
    return x;
}
static void salvar(const char *nome, int m, int n, const float *c) {
    uint64_t h[] = {(uint64_t)m, (uint64_t)n};
    size_t total = (size_t)m * n;
    FILE *arq = fopen(nome, "wb");
    if (!arq || fwrite(h, sizeof(uint64_t), 2, arq) != 2 ||
        fwrite(c, sizeof(float), total, arq) != total || fclose(arq))
        falha("Falha ao salvar o resultado.");
}

#ifdef USAR_MPI
static double distribuir(int rank, int p, int M, int K, int N,
                         float *A, float *B, float *C) {
    int qa[p], da[p], qc[p], dc[p], inicio = 0;
    for (int r = 0; r < p; ++r) {
        // Cada um dos primeiros M % p processos recebe uma linha extra.
        int linhas = M/p + (r < M%p);
        qa[r] = linhas*K; da[r] = inicio*K;
        qc[r] = linhas*N; dc[r] = inicio*N;
        inicio += linhas;
    }
    float *a = alocar(qa[rank]), *c = alocar(qc[rank]);
    memset(c, 0, sizeof(float)*qc[rank]);
    MPI_Barrier(MPI_COMM_WORLD);
    double t = agora();
    MPI_Scatterv(A, qa, da, MPI_FLOAT, a, qa[rank], MPI_FLOAT, 0, MPI_COMM_WORLD);
    MPI_Bcast(B, K*N, MPI_FLOAT, 0, MPI_COMM_WORLD);
    sequencial(qa[rank]/K, K, N, a, B, c);
    MPI_Gatherv(c, qc[rank], MPI_FLOAT, C, qc, dc, MPI_FLOAT, 0, MPI_COMM_WORLD);
    double local = agora()-t, maximo = 0;
    MPI_Reduce(&local, &maximo, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    free(a); free(c);
    return maximo;
}
#endif

int main(int argc, char **argv) {
    int rank = 0;
#ifdef USAR_MPI
    MPI_Init(&argc, &argv);
    int p, len;
    char nome[MPI_MAX_PROCESSOR_NAME];
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &p);
    MPI_Get_processor_name(nome, &len);
    fprintf(stderr, "RANK=%d HOST=%.*s\n", rank, len, nome);
    if (argc != 4) falha("Uso: matmul_mpi A.bin B.bin C.bin");
#else
    if (argc != 5 || (strcmp(argv[1],"cache") && strcmp(argv[1],"omp")))
        falha("Uso: matmul_local cache|omp A.bin B.bin C.bin");
    int usar_omp = !strcmp(argv[1],"omp");
    ++argv;
#endif
    int dim[3] = {0}, k_b;
    float *A = NULL, *B = NULL, *C = NULL;
    double io = 0, comp = 0, t;
    if (rank == 0) {
        t = agora();
        A = ler(argv[1], &dim[0], &dim[1]);
        B = ler(argv[2], &k_b, &dim[2]);
        if (dim[1] != k_b || dim[0] > INT_MAX / dim[2])
            falha("Dimensões incompatíveis ou saída grande demais.");
        C = alocar((size_t)dim[0]*dim[2]);
        io = agora()-t;
        memset(C, 0, sizeof(float)*dim[0]*dim[2]);
    }
#ifdef USAR_MPI
    MPI_Bcast(dim, 3, MPI_INT, 0, MPI_COMM_WORLD);
#endif
    int M = dim[0], K = dim[1], N = dim[2];
#ifdef USAR_MPI
    if (rank != 0) B = alocar((size_t)K*N);
    comp = distribuir(rank, p, M, K, N, A, B, C);
#else
    omp_set_dynamic(0);
    int equipe = 1;
    t = agora();
    if (usar_omp) equipe = com_openmp(M,K,N,A,B,C);
    else com_cache(M,K,N,A,B,C);
    comp = agora()-t;
    fprintf(stderr,"THREADS=%d\n", equipe);
#endif
    if (rank == 0) {
        t = agora();
        salvar(argv[3], M,N,C);
        io += agora()-t;
        printf("TEMPO_IO: %.9f | TEMPO_COMP: %.9f | GFLOPS: %.4f\n",
               io, comp, 2.0*M*K*N/(comp*1e9));
    }
    free(A); free(B); free(C);
#ifdef USAR_MPI
    MPI_Finalize();
#endif
    return 0;
}
