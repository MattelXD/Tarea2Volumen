// cauchy.hpp -- Sketch de Cauchy (Indyk 2000) + cache de tamano fijo.
// Tarea 2 2026, Topicos en Grandes Volumenes de Datos.
// Header-only, C++17.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace cs {

// ---------------------------------------------------------------- Mezclar
// splitmix64 (aritmetica modulo 2^64, natural con uint64_t).
inline uint64_t Mezclar(uint64_t z) {
    z += 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// ---------------------------------------------------------------- Entrada
// C_ji regenerada desde (sigma, j, i). Version "directa" (3 mezclas).
// j es el indice de fila 1..k (como en el pseudocodigo).
inline double Entrada(uint64_t sigma, uint64_t j, uint64_t i) {
    const uint64_t s = Mezclar(sigma);
    const uint64_t g = Mezclar(s ^ j);
    const uint64_t h = Mezclar(g ^ i);
    // 52 bits altos + 1/2, escalado por 2^-52  =>  u en (0,1), nunca 0 ni 1
    const double u = (static_cast<double>(h >> 12) + 0.5) * 0x1.0p-52;
    return std::tan(M_PI * (u - 0.5));
}

// ----------------------------------------------------------------- Sketch
struct Sketch {
    std::vector<double> y;   // k valores double
    uint32_t k = 0;
    uint64_t sigma = 0;
    uint64_t s = 0;                 // Mezclar(sigma), precalculado una vez
    std::vector<uint64_t> g;        // semilla de cada fila, precalculada una vez
};

inline Sketch Inicializar(uint32_t k, uint64_t sigma) {
    Sketch S;
    S.k = k;
    S.sigma = sigma;
    S.y.assign(k, 0.0);
    S.s = Mezclar(sigma);
    S.g.resize(k);
    for (uint32_t j = 0; j < k; ++j) S.g[j] = Mezclar(S.s ^ uint64_t(j + 1));
    return S;
}

// Suma c veces la columna de la IP i: y += c * C_{.,i}.  Costo O(k).
inline void Actualizar(Sketch& S, uint32_t i, double c) {
    for (uint32_t j = 0; j < S.k; ++j) {
        const uint64_t h = Mezclar(S.g[j] ^ uint64_t(i));
        const double u = (static_cast<double>(h >> 12) + 0.5) * 0x1.0p-52;
        S.y[j] += c * std::tan(M_PI * (u - 0.5));
    }
}

inline void Reiniciar(Sketch& S) { std::fill(S.y.begin(), S.y.end(), 0.0); }

// mediana(|ya - yb|).
inline double EstimarDistancia(const Sketch& A, const Sketch& B) {
    if (A.k != B.k || A.sigma != B.sigma)
        throw std::invalid_argument("sketches con distinto k o sigma");
    std::vector<double> d(A.k);
    for (uint32_t j = 0; j < A.k; ++j) d[j] = std::fabs(A.y[j] - B.y[j]);
    const size_t m = d.size() / 2;
    std::nth_element(d.begin(), d.begin() + m, d.end());
    double med = d[m];
    if (d.size() % 2 == 0) {  // k par: promedio de los dos centrales
        const double lo = *std::max_element(d.begin(), d.begin() + m);
        med = 0.5 * (med + lo);
    }
    return med;
}

// Suma de sketches (linealidad): R = A + B. Requiere mismo k y sigma.
inline Sketch Sumar(const Sketch& A, const Sketch& B) {
    if (A.k != B.k || A.sigma != B.sigma)
        throw std::invalid_argument("sketches con distinto k o sigma");
    Sketch R = A;
    for (uint32_t j = 0; j < A.k; ++j) R.y[j] += B.y[j];
    return R;
}

// ------------------------------------------------------------------ Cache
// Cache directo (direct-mapped) de B ranuras (ip, cuenta).
//   Registrar: ranura = hash(ip) mod B.
//     - vacia            -> guarda (ip, 1)
//     - misma ip         -> cuenta++
//     - otra ip (choque) -> Actualizar(S, ip_vieja, cuenta_vieja) y guarda (ip, 1)
//   Vaciar: descarga todas las ranuras ocupadas en S y las deja vacias.
// Memoria: B * 16 bytes, independiente del trafico.
// Registrar es O(1) (+ a lo mas 1 Actualizar); Vaciar es O(B) (+ <= B Actualizar).
struct Cache {
    struct Slot { uint32_t ip = 0; uint32_t _pad = 0; uint64_t cnt = 0; };  // cnt==0 => vacia
    std::vector<Slot> t;
    uint64_t B = 0;
    uint64_t n_actualizar = 0;   // llamadas a Actualizar hechas via cache (para phi_B)
    uint64_t n_paquetes = 0;     // paquetes registrados
};

inline Cache InicializarCache(uint64_t B) {
    if (B == 0) throw std::invalid_argument("B debe ser >= 1");
    Cache K;
    K.B = B;
    K.t.assign(B, Cache::Slot{});
    return K;
}

inline void Registrar(Sketch& S, Cache& K, uint32_t ip) {
    // Salt distinto al de Entrada para no correlacionar ranura y pesos.
    const uint64_t pos = Mezclar(uint64_t(ip) ^ 0xD1B54A32D192ED03ULL) % K.B;
    Cache::Slot& e = K.t[pos];
    ++K.n_paquetes;
    if (e.cnt != 0 && e.ip == ip) { ++e.cnt; return; }
    if (e.cnt != 0) {                         // choque: desalojar
        Actualizar(S, e.ip, static_cast<double>(e.cnt));
        ++K.n_actualizar;
    }
    e.ip = ip;
    e.cnt = 1;
}

inline void Vaciar(Sketch& S, Cache& K) {
    for (auto& e : K.t) {
        if (e.cnt != 0) {
            Actualizar(S, e.ip, static_cast<double>(e.cnt));
            ++K.n_actualizar;
            e.cnt = 0;
        }
    }
}

// phi_B = llamadas a Actualizar / paquetes (incluye las de Vaciar).
inline double Phi(const Cache& K) {
    return K.n_paquetes ? double(K.n_actualizar) / double(K.n_paquetes) : 0.0;
}

}  // namespace cs
