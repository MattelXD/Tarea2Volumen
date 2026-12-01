// test_sketchio.cpp -- Verifica los sketches guardados por `cambio --guardar`.
// Uso: ./test_sketchio <traza.bin> <sketches.bin>
// Reconstruye, con Actualizar por paquete (sin cache) y su propia asignacion de intervalos,
// el sketch de cada intervalo y el de la traza completa, y los compara con lo guardado.
#include <cstdio>
#include "sketchio.hpp"
#include "trace.hpp"
using namespace cs;

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "uso: %s <traza.bin> <sketches.bin>\n", argv[0]); return 1; }
    ArchivoSketches a = cargar_sketches(argv[2]);
    const uint64_t Tus = a.h.T_us, t0 = a.h.t0_us;
    std::vector<Sketch> ref;      // ref[q-1]
    std::vector<uint64_t> Nref;
    Sketch total = Inicializar(a.h.k, a.h.sigma);
    uint64_t primero_ts = 0, ultimo_ts = 0, npk = 0;
    tr::leer(argv[1], [&](const tr::Pkt& p) {
        if (npk++ == 0) primero_ts = p.ts_us;
        ultimo_ts = p.ts_us;
        uint64_t d = p.ts_us > t0 ? p.ts_us - t0 : 0;
        uint64_t q = d == 0 ? 1 : (d + Tus - 1) / Tus;      // (t0+(q-1)T, t0+qT]
        while (ref.size() < q) { ref.push_back(Inicializar(a.h.k, a.h.sigma)); Nref.push_back(0); }
        Actualizar(ref[q - 1], p.dst, 1.0);
        Actualizar(total, p.dst, 1.0);
        ++Nref[q - 1];
    });
    bool ok = true;
    std::printf("k=%u sigma=%llu T=%.0f s, t0 coincide: %s\n", a.h.k, (unsigned long long)a.h.sigma,
                Tus / 1e6, a.h.t0_us == primero_ts ? "si" : "NO");
    ok &= a.h.t0_us == primero_ts;
    const uint64_t Q = ((ultimo_ts - t0) + Tus - 1) / Tus;
    std::printf("intervalos guardados: %zu (Q = %llu)  recalculados: %zu\n", a.iv.size(),
                (unsigned long long)Q, ref.size());
    ok &= a.iv.size() == ref.size() && a.iv.size() == Q;

    double peor = 0;
    for (size_t i = 0; i < a.iv.size() && i < ref.size(); ++i) {
        const auto& it = a.iv[i];
        bool cerr_ok = it.cerrado == (i + 1 < a.iv.size());   // solo el ultimo es "no cerrado"
        bool n_ok = it.q == i + 1 && it.N == Nref[i];
        double num = 0, den = 0;
        for (uint32_t j = 0; j < a.h.k; ++j) {
            num = std::max(num, std::fabs(it.S.y[j] - ref[i].y[j]));
            den = std::max(den, std::fabs(ref[i].y[j]));
        }
        double rel = den > 0 ? num / den : num;
        peor = std::max(peor, rel);
        ok &= cerr_ok && n_ok && rel < 1e-9;
    }
    std::printf("max diferencia relativa por intervalo (guardado vs Actualizar por paquete): %.3e\n", peor);

    Sketch st = sketch_total(a);
    double num = 0, den = 0;
    for (uint32_t j = 0; j < a.h.k; ++j) {
        num = std::max(num, std::fabs(st.y[j] - total.y[j]));
        den = std::max(den, std::fabs(total.y[j]));
    }
    std::printf("suma de los sketches guardados vs sketch de la traza completa: %.3e (relativa)\n", num / den);
    ok &= num / den < 1e-9;
    std::printf("RESULTADO: %s\n", ok ? "OK" : "FALLA");
    return ok ? 0 : 1;
}
