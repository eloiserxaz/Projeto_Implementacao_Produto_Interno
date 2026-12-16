CFLAGS = -Wall -Wextra -std=c99 -D_GNU_SOURCE -O3
MPICC = mpicc
N ?= 1000
THREADS ?= 4
.PHONY: all original verificar local mpi FORCE
all: original matmul_local matmul_mpi

original:
	$(MAKE) -C .. bin
	$(MAKE) -C .. bin/matmul_o3

cache.h: FORCE
	python3 configurar.py

matmul_local: matmul_u2.c calculos.h cache.h
	gcc $(CFLAGS) -fopenmp $< -o $@

matmul_mpi: matmul_u2.c calculos.h cache.h
	$(MPICC) $(CFLAGS) -DUSAR_MPI $< -o $@ $(LDLIBS)

verificar: all
	python3 medir.py verificar 101 $(THREADS)

local: original matmul_local
	python3 medir.py local $(N) $(THREADS)

mpi: original matmul_mpi
	python3 medir.py mpi $(N) $(THREADS)
