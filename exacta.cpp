// exacta.cpp -- Referencia exacta (Actividad 1.3).
// Calcula, con una tabla hash IP -> cuenta por intervalo, Nq y Lq = ||x_q - x_{q-1}||_1
// para intervalos consecutivos, siguiendo la logica del Algoritmo 2 (sin sketch).
//
// Uso: ./exacta <traza.bin> <T_segundos> [salida.csv]
// Salida CSV: q,Nq,Nq_ant,Lq,rq,distintas_q
// Resumen en stderr: paquetes, D, Q, comparaciones emitidas (debe ser Q-2), memoria.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include "trace.hpp"

using Tabla = std::unordered_map<uint32_t, uint64_t>;

// L1 exacta entre dos tablas: O(|cur| + 1) consultas a prev, sin recorrer prev entera.
//   L = sum_{i in cur} |c_i - p_i|  +  sum_{i in prev \ cur} p_i
// donde la ultima suma = Nprev - sum_{i in cur, i en prev} p_i.
inline uint64_t distancia_l1(const Tabla& cur, const Tabla& prev, uint64_t Nprev) {
    uint64_t L = 0, matched_prev = 0;
    for (const auto& kv : cur) {
        auto it = prev.find(kv.first);
        const uint64_t p = (it == prev.end()) ? 0 : it->second;
        L += kv.second > p ? kv.second - p : p - kv.second;
        matched_prev += p;
    }
    return L + (Nprev - matched_prev);
}

#ifndef EXACTA_NO_MAIN
int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "uso: %s <traza.bin> <T_seg> [salida.csv]\n", argv[0]);
        return 1;
    }
    const std::string ruta = argv[1];
    const double T = std::atof(argv[2]);
    const uint64_t Tus = (uint64_t)std::llround(T * 1e6);  // T en microsegundos (enteros exactos)
    FILE* out = argc > 3 ? std::fopen(argv[3], "w") : stdout;
    if (!out) { std::perror("salida"); return 1; }
    std::fprintf(out, "q,Nq,Nq_ant,Lq,rq,distintas_q\n");

    Tabla A, P;               // actual y anterior
    uint64_t NA = 0, NP = 0;  // paquetes por intervalo
    uint64_t q = 1, npk = 0, emitidas = 0, max_distintas = 0;
    uint64_t t0 = 0, tlast = 0;  // microsegundos desde epoch
    bool primero = true;

    auto cerrar = [&]() {  // cierra el intervalo q
        max_distintas = std::max<uint64_t>(max_distintas, A.size() + P.size());
        if (q >= 2) {
            const uint64_t L = distancia_l1(A, P, NP);
            const uint64_t den = NA + NP;
            // r_q solo esta definido si Nq + Nq-1 > 0
            const double r = den ? double(L) / double(den) : std::nan("");
            std::fprintf(out, "%llu,%llu,%llu,%llu,%.9f,%zu\n", (unsigned long long)q,
                         (unsigned long long)NA, (unsigned long long)NP,
                         (unsigned long long)L, r, A.size());
            ++emitidas;
        }
        std::swap(A, P);  // A pasa a ser el anterior
        NP = NA;
        A.clear(); NA = 0;
        ++q;
    };

    npk = tr::leer(ruta, [&](const tr::Pkt& p) {
        if (primero) { t0 = p.ts_us; primero = false; }
        tlast = p.ts_us;
        // intervalo q cubre (t0+(q-1)T, t0+qT]; el primer paquete cae en el 1
        while (p.ts_us > t0 + q * Tus) cerrar();  // paquetes con ts < t0 (desorden) caen en el intervalo actual
        ++A[p.dst];  // la clave es la IP de destino
        ++NA;
    });
    // el intervalo q en curso (ultimo) nunca se cierra: no se compara

    const uint64_t dus = tlast > t0 ? tlast - t0 : 0;
    const double D = double(dus) / 1e6;
    const uint64_t Q = (dus + Tus - 1) / Tus;  // ceil(D/T) en enteros
    std::fprintf(stderr, "paquetes leidos : %llu\n", (unsigned long long)npk);
    std::fprintf(stderr, "duracion D      : %.3f s\n", D);
    std::fprintf(stderr, "T = %.0f s -> Q = ceil(D/T) = %llu intervalos\n", T, (unsigned long long)Q);
    std::fprintf(stderr, "comparaciones   : %llu (esperadas Q-2 = %lld) %s\n",
                 (unsigned long long)emitidas, (long long)Q - 2,
                 (long long)emitidas == (long long)Q - 2 ? "OK" : "<-- NO COINCIDE");
    // unordered_map: ~ (clave+valor 16 B + nodo/puntero ~16 B + bucket 8 B) por entrada
    std::fprintf(stderr, "memoria tablas  : pico %llu entradas (actual+anterior) ~ %.1f MiB\n",
                 (unsigned long long)max_distintas, max_distintas * 40.0 / (1 << 20));
    if (out != stdout) std::fclose(out);
    return 0;
}
#endif
