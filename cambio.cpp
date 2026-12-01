// cambio.cpp -- Algoritmo 2: cambio de trafico entre intervalos consecutivos
// con sketch de Cauchy + cache de tamano fijo.  (Actividades 1 y 2.1)
//
// Uso: ./cambio <traza.bin> [opciones]
//   -T SEG            largo del intervalo en segundos (por defecto 60)
//   -k N              filas del sketch (por defecto 512)
//   -s SEMILLA        sigma de 64 bits (por defecto 42)
//   -B N              ranuras del cache; B=0 => sin cache, Actualizar por paquete (def. 4096)
//   --exacto          calcula tambien Lq exacto (tablas hash, solo referencia) y el error
//   --hasta-q Q       termina al cerrar el intervalo Q (p.ej. medir sin cache en 1 intervalo)
//   --verif-cache     verificacion del cache: corre en paralelo el sketch con cache y el sketch
//                     con Actualizar por paquete, y reporta la diferencia relativa en la
//                     primera comparacion (q=2). Con -T 10 es la prueba pedida en 1.2.
//   --guardar ARCH    guarda el sketch de cada intervalo (formato en sketchio.hpp), incluido el
//                     ultimo intervalo (en curso) ya vaciado y marcado como no cerrado.
//                     Necesario para la Actividad 2.2 (comparar dias, sumar sketches).
//   -o SALIDA.csv     CSV (por defecto stdout)
// CSV: q,Nq,Nq_ant,Lhat,rhat[,L,r,err_rel]
// Resumen (stderr): D, Q, comparaciones, phi_B, throughput, memoria.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#define EXACTA_NO_MAIN
#include "exacta.cpp"   // Tabla y distancia_l1 (referencia exacta)
#include "cauchy.hpp"
#include "sketchio.hpp"
using namespace cs;

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "uso: %s <traza.bin> [-T s] [-k n] [-s sigma] [-B n] [--exacto] [--hasta-q Q] [--verif-cache] [--guardar arch] [-o csv]\n", argv[0]); return 1; }
    std::string ruta = argv[1], salida, guardar;
    double T = 60; uint32_t k = 512; uint64_t sigma = 42, B = 4096, hasta_q = 0;
    bool exacto = false, verif = false;
    for (int a = 2; a < argc; ++a) {
        std::string o = argv[a];
        auto sig = [&]() -> const char* { if (a + 1 >= argc) { std::fprintf(stderr, "falta valor para %s\n", o.c_str()); std::exit(1); } return argv[++a]; };
        if (o == "-T") T = std::atof(sig());
        else if (o == "-k") k = (uint32_t)std::atoi(sig());
        else if (o == "-s") sigma = std::strtoull(sig(), 0, 0);
        else if (o == "-B") B = std::strtoull(sig(), 0, 0);
        else if (o == "-o") salida = sig();
        else if (o == "--hasta-q") hasta_q = std::strtoull(sig(), 0, 0);
        else if (o == "--guardar") guardar = sig();
        else if (o == "--exacto") exacto = true;
        else if (o == "--verif-cache") { verif = true; exacto = false; }
        else { std::fprintf(stderr, "opcion desconocida: %s\n", o.c_str()); return 1; }
    }
    if (verif && B == 0) { std::fprintf(stderr, "--verif-cache requiere B>0\n"); return 1; }
    const uint64_t Tus = (uint64_t)std::llround(T * 1e6);
    FILE* out = salida.empty() ? stdout : std::fopen(salida.c_str(), "w");
    if (!out) { std::perror("salida"); return 1; }
    std::fprintf(out, exacto ? "q,Nq,Nq_ant,Lhat,rhat,L,r,err_rel\n" : "q,Nq,Nq_ant,Lhat,rhat\n");

    const bool con_cache = B > 0;
    Sketch A = Inicializar(k, sigma), P = Inicializar(k, sigma);   // actual y anterior
    Cache K = InicializarCache(con_cache ? B : 1);
    Sketch Ad, Pd;                                                  // solo --verif-cache
    if (verif) { Ad = Inicializar(k, sigma); Pd = Inicializar(k, sigma); }
    Tabla Ae, Pe;                                                   // solo --exacto
    uint64_t NA = 0, NP = 0, q = 1, npk = 0, emitidas = 0, upd_directas = 0;
    uint64_t t0 = 0, tlast = 0;
    bool primero = true, parado = false;
    EscritorSketches esc;   // se abre con el primer paquete, cuando se conoce t0

    auto cerrar = [&]() {
        if (con_cache) Vaciar(A, K);                                 // antes de estimar
        if (esc.activo()) esc.escribir(q, NA, true, A);              // guardar A como sketch del intervalo q
        if (q >= 2) {
            const double Lh = EstimarDistancia(A, P);
            const uint64_t den = NA + NP;
            const double rh = den ? Lh / double(den) : std::nan("");
            std::fprintf(out, "%llu,%llu,%llu,%.6f,%.9f", (unsigned long long)q,
                         (unsigned long long)NA, (unsigned long long)NP, Lh, rh);
            if (exacto) {
                const uint64_t L = distancia_l1(Ae, Pe, NP);
                const double r = den ? double(L) / double(den) : std::nan("");
                std::fprintf(out, ",%llu,%.9f,%.9f", (unsigned long long)L, r,
                             L ? std::fabs(Lh - double(L)) / double(L) : std::nan(""));
            }
            std::fprintf(out, "\n");
            ++emitidas;
            if (verif) {
                const double Ld = EstimarDistancia(Ad, Pd);
                double mx = 0;
                for (uint32_t j = 0; j < k; ++j) {
                    mx = std::max(mx, std::fabs(A.y[j] - Ad.y[j]));
                    mx = std::max(mx, std::fabs(P.y[j] - Pd.y[j]));
                }
                std::fprintf(stderr, "[verif-cache] T=%.0f s, k=%u, sigma=%llu, B=%llu, intervalos 1 y 2\n", T, k, (unsigned long long)sigma, (unsigned long long)B);
                std::fprintf(stderr, "  L con cache         = %.9f\n  L por paquete       = %.9f\n  diferencia relativa = %.3e\n  max|y_cache - y_directo| = %.3e\n  phi_B = %.4f\n",
                             Lh, Ld, std::fabs(Lh - Ld) / Ld, mx, Phi(K));
                parado = true;
            }
        }
        if (hasta_q && q >= hasta_q) parado = true;
        std::swap(A, P); NP = NA; Reiniciar(A); NA = 0;
        if (verif) { std::swap(Ad, Pd); Reiniciar(Ad); }
        if (exacto) { std::swap(Ae, Pe); Ae.clear(); }
        ++q;
    };

    auto t_ini = std::chrono::steady_clock::now();
    npk = tr::leer(ruta, [&](const tr::Pkt& p) -> bool {
        if (primero) {
            t0 = p.ts_us; primero = false;
            if (!guardar.empty()) esc.abrir(guardar, k, sigma, Tus, t0);
        }
        tlast = p.ts_us;
        while (p.ts_us > t0 + q * Tus) { cerrar(); if (parado) return false; }
        if (con_cache) Registrar(A, K, p.dst);
        else { Actualizar(A, p.dst, 1.0); ++upd_directas; }
        if (verif) Actualizar(Ad, p.dst, 1.0);
        if (exacto) ++Ae[p.dst];
        ++NA;
        return true;
    });
    // el intervalo en curso no se compara; se vacia solo para que phi_B cuente todo
    if (!parado && con_cache) Vaciar(A, K);
    // Para 2.2: el ultimo intervalo tambien se guarda (ya vaciado), marcado como NO cerrado.
    if (!parado && esc.activo()) esc.escribir(q, NA, false, A);
    esc.cerrar();
    const double seg = std::chrono::duration<double>(std::chrono::steady_clock::now() - t_ini).count();

    const uint64_t dus = tlast > t0 ? tlast - t0 : 0;
    const uint64_t Q = (dus + Tus - 1) / Tus;
    std::fprintf(stderr, "paquetes procesados: %llu   D = %.3f s   T = %.0f s   Q = %llu\n",
                 (unsigned long long)npk, dus / 1e6, T, (unsigned long long)Q);
    if (!parado) std::fprintf(stderr, "comparaciones emitidas: %llu (esperadas Q-2 = %lld) %s\n", (unsigned long long)emitidas,
                 (long long)Q - 2, (long long)emitidas == (long long)Q - 2 ? "OK" : "<-- NO COINCIDE");
    else std::fprintf(stderr, "comparaciones emitidas: %llu (ejecucion detenida antes del final)\n", (unsigned long long)emitidas);
    const double phi = con_cache ? Phi(K) : 1.0;
    std::fprintf(stderr, "k=%u sigma=%llu B=%llu  phi_B=%.4f  throughput=%.0f paq/s (%.2f s)\n", k,
                 (unsigned long long)sigma, (unsigned long long)B, phi, npk / seg, seg);
    std::fprintf(stderr, "memoria del algoritmo: 2k doubles = %zu B + cache %llu B = %.1f KiB\n",
                 size_t(2) * k * 8, (unsigned long long)(con_cache ? B * sizeof(Cache::Slot) : 0),
                 (2.0 * k * 8 + (con_cache ? B * sizeof(Cache::Slot) : 0)) / 1024.0);
    if (out != stdout) std::fclose(out);
    return 0;
}
