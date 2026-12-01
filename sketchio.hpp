// sketchio.hpp -- Guardar y cargar los sketches de cada intervalo (Actividad 2.2).
//
// Formato binario (little-endian), un archivo por traza:
//   Cabecera (48 bytes):
//     char[8]  magic = "CAUCHY01"
//     uint32   k
//     uint32   reservado (0)
//     uint64   sigma
//     uint64   T_us        largo del intervalo en microsegundos
//     uint64   t0_us       timestamp del primer paquete
//     uint64   n_intervalos  (se completa al cerrar el archivo)
//   Por cada intervalo q = 1..n_intervalos, en orden:
//     uint64   q
//     uint64   N           paquetes del intervalo
//     uint8    cerrado     1 = intervalo cerrado por el Algoritmo 2; 0 = el ultimo (en curso)
//     uint8[7] relleno
//     double[k] y          sketch YA VACIADO (el cache esta descargado)
//
// Los intervalos vacios por huecos de tiempo tambien se guardan (y = 0, N = 0), asi el
// intervalo q siempre es el q-esimo desde t0 y se puede comparar entre dos trazas.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include "cauchy.hpp"

namespace cs {

struct CabeceraSketches {
    char magic[8];
    uint32_t k, reservado;
    uint64_t sigma, T_us, t0_us, n_intervalos;
};
static_assert(sizeof(CabeceraSketches) == 48, "cabecera de 48 bytes");

struct IntervaloGuardado {
    uint64_t q = 0, N = 0;
    bool cerrado = false;
    Sketch S;
};

struct ArchivoSketches {
    CabeceraSketches h{};
    std::vector<IntervaloGuardado> iv;   // iv[q-1] es el intervalo q
};

// ----------------------------------------------------------------- escritura
class EscritorSketches {
    FILE* f = nullptr;
    CabeceraSketches h{};
public:
    EscritorSketches() = default;
    EscritorSketches(const std::string& ruta, uint32_t k, uint64_t sigma,
                     uint64_t T_us, uint64_t t0_us) { abrir(ruta, k, sigma, T_us, t0_us); }
    ~EscritorSketches() { cerrar(); }
    EscritorSketches(const EscritorSketches&) = delete;
    EscritorSketches& operator=(const EscritorSketches&) = delete;

    void abrir(const std::string& ruta, uint32_t k, uint64_t sigma, uint64_t T_us, uint64_t t0_us) {
        f = std::fopen(ruta.c_str(), "wb");
        if (!f) throw std::runtime_error("no se pudo crear " + ruta);
        std::memset(&h, 0, sizeof h);
        std::memcpy(h.magic, "CAUCHY01", 8);
        h.k = k; h.sigma = sigma; h.T_us = T_us; h.t0_us = t0_us; h.n_intervalos = 0;
        std::fwrite(&h, sizeof h, 1, f);
    }
    bool activo() const { return f != nullptr; }

    // S debe estar vaciado (cache descargado) antes de llamar.
    void escribir(uint64_t q, uint64_t N, bool cerrado, const Sketch& S) {
        const uint8_t c = cerrado ? 1 : 0, pad[7] = {0};
        std::fwrite(&q, 8, 1, f);
        std::fwrite(&N, 8, 1, f);
        std::fwrite(&c, 1, 1, f);
        std::fwrite(pad, 1, 7, f);
        std::fwrite(S.y.data(), sizeof(double), S.k, f);
        ++h.n_intervalos;
    }
    void cerrar() {
        if (!f) return;
        std::fseek(f, 0, SEEK_SET);          // completa n_intervalos en la cabecera
        std::fwrite(&h, sizeof h, 1, f);
        std::fclose(f);
        f = nullptr;
    }
};

// ------------------------------------------------------------------- lectura
inline ArchivoSketches cargar_sketches(const std::string& ruta) {
    FILE* f = std::fopen(ruta.c_str(), "rb");
    if (!f) throw std::runtime_error("no se pudo abrir " + ruta);
    ArchivoSketches a;
    if (std::fread(&a.h, sizeof a.h, 1, f) != 1 || std::memcmp(a.h.magic, "CAUCHY01", 8) != 0) {
        std::fclose(f);
        throw std::runtime_error(ruta + ": no es un archivo de sketches (magic)");
    }
    a.iv.resize(a.h.n_intervalos);
    for (auto& it : a.iv) {
        uint8_t c, pad[7];
        bool ok = std::fread(&it.q, 8, 1, f) == 1 && std::fread(&it.N, 8, 1, f) == 1 &&
                  std::fread(&c, 1, 1, f) == 1 && std::fread(pad, 1, 7, f) == 7;
        it.cerrado = c != 0;
        it.S = Inicializar(a.h.k, a.h.sigma);
        ok = ok && std::fread(it.S.y.data(), sizeof(double), a.h.k, f) == a.h.k;
        if (!ok) { std::fclose(f); throw std::runtime_error(ruta + ": archivo truncado"); }
    }
    std::fclose(f);
    return a;
}

// Suma de TODOS los sketches de un archivo = sketch de la traza completa (linealidad).
// Incluye el ultimo intervalo (ya vaciado), como pide la Actividad 2.2.
inline Sketch sketch_total(const ArchivoSketches& a) {
    Sketch R = Inicializar(a.h.k, a.h.sigma);
    for (const auto& it : a.iv) R = Sumar(R, it.S);
    return R;
}

}  // namespace cs
