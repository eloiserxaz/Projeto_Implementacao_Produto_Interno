#ifndef CALCULOS_H
#define CALCULOS_H
#include <stddef.h>
#include "cache.h"

// As três funções recebem C zerada e vetores em ordem de linhas.
// A tem M x K, B tem K x N e C tem M x N elementos.
#define PARAMETROS size_t M, size_t K, size_t N, const float *restrict A, \
                   const float *restrict B, float *restrict C

static inline void sequencial(PARAMETROS) {
    for (size_t i = 0; i < M; ++i)
        for (size_t k = 0; k < K; ++k) {
            float a = A[i*K+k];
            for (size_t j = 0; j < N; ++j)
                C[i*N+j] += a * B[k*N+j];
        }
}

static inline size_t menor(size_t a, size_t b) { return a < b ? a : b; }

static inline void com_cache(PARAMETROS) {
    // Os laços externos escolhem as regiões. Os internos multiplicam os blocos.
    for (size_t ii = 0; ii < M; ii += BLOCO)
        for (size_t jj = 0; jj < N; jj += BLOCO)
            for (size_t kk = 0; kk < K; kk += BLOCO)
                for (size_t i = ii; i < menor(ii+BLOCO, M); ++i)
                    for (size_t k = kk; k < menor(kk+BLOCO, K); ++k) {
                        float a = A[i*K+k];
                        for (size_t j = jj; j < menor(jj+BLOCO, N); ++j)
                            C[i*N+j] += a * B[k*N+j];
                    }
}

#ifdef _OPENMP
#include <omp.h>
static inline int com_openmp(PARAMETROS) {
    // Cada linha de C pertence a uma thread. A e B são somente leitura.
    int equipe = 1;
    #pragma omp parallel for default(none) shared(M,K,N,A,B,C,equipe) schedule(static)
    for (size_t i = 0; i < M; ++i) {
        if (i == 0) equipe = omp_get_num_threads();
        for (size_t k = 0; k < K; ++k) {
            float a = A[i*K+k];
            for (size_t j = 0; j < N; ++j)
                C[i*N+j] += a * B[k*N+j];
        }
    }
    return equipe;
}
#endif
#undef PARAMETROS
#endif
