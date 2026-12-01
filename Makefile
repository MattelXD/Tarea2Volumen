CXX      ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall

all: verificar exacta cambio test_sketchio

verificar: verificar.cpp cauchy.hpp
	$(CXX) $(CXXFLAGS) -o verificar verificar.cpp

exacta: exacta.cpp trace.hpp
	$(CXX) $(CXXFLAGS) -o exacta exacta.cpp

cambio: cambio.cpp exacta.cpp cauchy.hpp trace.hpp sketchio.hpp
	$(CXX) $(CXXFLAGS) -o cambio cambio.cpp

test_sketchio: test_sketchio.cpp sketchio.hpp cauchy.hpp trace.hpp
	$(CXX) $(CXXFLAGS) -o test_sketchio test_sketchio.cpp

# Pruebas: sketch/pesos/cache y referencia exacta (contra Python independiente)
test: verificar exacta
	./verificar && python3 test_exacta.py 10 && python3 test_exacta.py 30

clean:
	rm -f verificar exacta cambio test_sketchio sintetica.bin salida_test.csv
