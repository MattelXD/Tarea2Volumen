// comparar_dias.cpp -- Actividad 2.2, lado sketch.
// Compara dos archivos de sketches (generados con `cambio --guardar`):
//   1) por intervalo: L^_q = estimador sobre (y25_q - y26_q), solo intervalos CERRADOS en ambos;
//   2) trazas completas: suma de todos los sketches de cada dia (incluye el ultimo intervalo,
//      ya vaciado), y L^ entre ambas sumas, por linealidad.
//
// Uso: ./comparar_dias A.bin B.bin <prefijo_salida> [--permitir-sigma-distinta]
// Salidas:  <prefijo>_intervalos.csv : q,NA,NB,Lhat,rhat
//           <prefijo>_total.csv      : NA,NB,Lhat,rhat,absdif_N,sigmaA,sigmaB
//
// Con --permitir-sigma-distinta se calcula igual la mediana de |yA - yB| aunque las semillas
// difieran (experimento "semillas distintas"): el resultado NO estima nada, y eso es lo que
// se quiere mostrar.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include "sketchio.hpp"
using namespace cs;

// Mediana de |ya - yb| SIN exigir misma sigma (solo mismo k).
static double mediana_sin_chequeo(const Sketch& a, const Sketch& b) {
    std::vector<double> d(a.k);
    for (uint32_t j = 0; j < a.k; ++j) d[j] = std::fabs(a.y[j] - b.y[j]);
    const size_t m = d.size() / 2;
    std::nth_element(d.begin(), d.begin() + m, d.end());
    double med = d[m];
    if (d.size() % 2 == 0) med = 0.5 * (med + *std::max_element(d.begin(), d.begin() + m));
    return med;
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "uso: %s A.bin B.bin <prefijo> [--permitir-sigma-distinta]\n", argv[0]);
        return 1;
    }
    const std::string pre = argv[3];
    const bool permitir = argc > 4 && std::string(argv[4]) == "--permitir-sigma-distinta";
    ArchivoSketches A = cargar_sketches(argv[1]), B = cargar_sketches(argv[2]);

    if (A.h.k != B.h.k || A.h.T_us != B.h.T_us) {
        std::fprintf(stderr, "error: k o T distintos (k: %u/%u, T: %.0f/%.0f s)\n", A.h.k, B.h.k,
                     A.h.T_us / 1e6, B.h.T_us / 1e6);
        return 1;
    }
    const bool misma_sigma = A.h.sigma == B.h.sigma;
    if (!misma_sigma && !permitir) {
        std::fprintf(stderr,
                     "error: las semillas difieren (%llu vs %llu). Los sketches no son comparables.\n"
                     "       Use --permitir-sigma-distinta solo para el experimento de semillas distintas.\n",
                     (unsigned long long)A.h.sigma, (unsigned long long)B.h.sigma);
        return 1;
    }
    if (!misma_sigma) std::fprintf(stderr, "AVISO: semillas distintas; el resultado no es un estimador valido.\n");
    auto estimar = [&](const Sketch& a, const Sketch& b) { return mediana_sin_chequeo(a, b); };

    // ---- por intervalo: q cerrado en ambos
    FILE* fi = std::fopen((pre + "_intervalos.csv").c_str(), "w");
    if (!fi) { std::perror("intervalos"); return 1; }
    std::fprintf(fi, "q,NA,NB,Lhat,rhat\n");
    const size_t n = std::min(A.iv.size(), B.iv.size());
    size_t comparados = 0;
    for (size_t i = 0; i < n; ++i) {
        if (!A.iv[i].cerrado || !B.iv[i].cerrado) continue;
        const double L = estimar(A.iv[i].S, B.iv[i].S);
        const uint64_t den = A.iv[i].N + B.iv[i].N;
        std::fprintf(fi, "%llu,%llu,%llu,%.6f,%.9f\n", (unsigned long long)A.iv[i].q,
                     (unsigned long long)A.iv[i].N, (unsigned long long)B.iv[i].N, L,
                     den ? L / double(den) : std::nan(""));
        ++comparados;
    }
    std::fclose(fi);

    // ---- trazas completas: suma de sketches (linealidad), incluye el ultimo intervalo
    Sketch SA = sketch_total(A), SB = sketch_total(B);
    uint64_t NA = 0, NB = 0;
    for (const auto& it : A.iv) NA += it.N;
    for (const auto& it : B.iv) NB += it.N;
    const double Lt = estimar(SA, SB);
    FILE* ft = std::fopen((pre + "_total.csv").c_str(), "w");
    if (!ft) { std::perror("total"); return 1; }
    std::fprintf(ft, "NA,NB,Lhat,rhat,absdif_N,sigmaA,sigmaB\n");
    std::fprintf(ft, "%llu,%llu,%.6f,%.9f,%llu,%llu,%llu\n", (unsigned long long)NA,
                 (unsigned long long)NB, Lt, (NA + NB) ? Lt / double(NA + NB) : std::nan(""),
                 (unsigned long long)(NA > NB ? NA - NB : NB - NA), (unsigned long long)A.h.sigma,
                 (unsigned long long)B.h.sigma);
    std::fclose(ft);

    std::fprintf(stderr, "k=%u T=%.0f s sigma=%llu/%llu | intervalos: A=%zu B=%zu, comparados (cerrados en ambos)=%zu\n",
                 A.h.k, A.h.T_us / 1e6, (unsigned long long)A.h.sigma, (unsigned long long)B.h.sigma,
                 A.iv.size(), B.iv.size(), comparados);
    std::fprintf(stderr, "trazas completas: NA=%llu NB=%llu  Lhat=%.1f  rhat=%.4f  |NA-NB|=%llu\n",
                 (unsigned long long)NA, (unsigned long long)NB, Lt, Lt / double(NA + NB),
                 (unsigned long long)(NA > NB ? NA - NB : NB - NA));
    return 0;
}
