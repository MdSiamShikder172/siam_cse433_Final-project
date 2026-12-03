

CC      = gcc
CFLAGS  = -O2 -Wall -Wextra -std=c11
CPPFLAGS += -D_POSIX_C_SOURCE=200809L
ifeq ($(shell uname -s),Darwin)
OMP_PREFIX ?= $(shell brew --prefix libomp 2>/dev/null)
OMPFLAGS = -Xpreprocessor -fopenmp -I$(OMP_PREFIX)/include
OMPLIBS = -L$(OMP_PREFIX)/lib -Wl,-rpath,$(OMP_PREFIX)/lib -lomp
else
OMPFLAGS = -fopenmp
OMPLIBS = -fopenmp
endif
LDLIBS  = -lm

all: benchmark gen_image

MPICC = mpicc

mpi: benchmark_mpi

benchmark_mpi: src/mpi_benchmark.c src/filters.c src/pgm.c src/filters.h src/pgm.h
	$(MPICC) $(CPPFLAGS) $(CFLAGS) -o benchmark_mpi src/mpi_benchmark.c src/filters.c src/pgm.c $(LDLIBS)

benchmark: src/main.c src/filters.c src/pgm.c src/filters.h src/pgm.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) $(LDFLAGS) -o benchmark src/main.c src/filters.c src/pgm.c $(OMPLIBS) $(LDLIBS)

gen_image: src/gen_image.c src/pgm.c src/pgm.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o gen_image src/gen_image.c src/pgm.c $(LDLIBS)

.PHONY: all run show clean test mpi run-mpi test-mpi

test: all
	python3 tests/test_project.py

run: all
	bash run_benchmark.sh


show:
	bash show_all.sh

run-mpi: mpi
	mpirun -np 4 ./benchmark_mpi demo.pgm 5

test-mpi: mpi
	python3 tests/test_mpi.py

clean:
	rm -f benchmark gen_image benchmark_mpi out_*.pgm mpi_out_*.pgm \
	      results.csv results_mpi.csv speedup_curves.png
