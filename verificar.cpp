// verificar.cpp -- Verificacion de pesos, sketch y cache (Actividad 1.2).
// Uso: ./verificar [k=512] [sigma=42] [B=4096]
#include <cstdio>
#include <cstdlib>
#include <random>
#include <unordered_map>
#include "cauchy.hpp"
using namespace cs;

static double mediana(std::vector<double> v) {
    size_t m = v.size() / 2;
    std::nth_element(v.begin(), v.begin() + m, v.end());
    return v[m];
}

int main(int argc, char** argv) {
    uint32_t k = argc > 1 ? atoi(argv[1]) : 512;
    uint64_t sigma = argc > 2 ? strtoull(argv[2], 0, 0) : 42;
    int ok = 1;

    // 0. Valores de referencia del enunciado
    printf("[0] Valores de referencia\n");
    printf("    Mezclar(0) = 0x%016llX (esperado 0xE220A8397B1DCDAF)\n",
           (unsigned long long)Mezclar(0));
    ok &= Mezclar(0) == 0xE220A8397B1DCDAFULL;
    const uint32_t ip = 0xC0A80001;  // 192.168.0.1
    for (int j = 1; j <= 3; ++j) printf("    Entrada(42,%d,ip) = %.9f\n", j, Entrada(42, j, ip));
    printf("    esperado: -0.889927650, -2.088573016, -26.926917514\n");
    ok &= std::fabs(Entrada(42, 1, ip) + 0.889927650) < 1e-8;
    ok &= std::fabs(Entrada(42, 2, ip) + 2.088573016) < 1e-8;
    ok &= std::fabs(Entrada(42, 3, ip) + 26.926917514) < 1e-8;

    // 1. mediana(|C_ji|) ~ 1 sobre >= 1e6 entradas
    {
        const size_t N = 2000000;
        std::vector<double> v(N);
        for (size_t t = 0; t < N; ++t) v[t] = std::fabs(Entrada(sigma, 1 + t % 512, t / 512));
        double m = mediana(v);
        printf("[1] mediana(|C_ji|) sobre %zu entradas = %.5f (esperado ~1)\n", N, m);
        ok &= std::fabs(m - 1.0) < 0.01;
    }

    // 2. Determinismo
    {
        bool det = true;
        for (int t = 0; t < 1000; ++t) {
            uint64_t j = 1 + t % 512, i = 7919ULL * t;
            det &= Entrada(sigma, j, i) == Entrada(sigma, j, i);
        }
        // Actualizar coincide con Entrada
        Sketch S = Inicializar(k, sigma);
        Actualizar(S, ip, 1.0);
        for (uint32_t j = 0; j < k; ++j) det &= S.y[j] == Entrada(sigma, j + 1, ip);
        printf("[2] determinismo y coherencia Actualizar/Entrada: %s\n", det ? "OK" : "FALLA");
        ok &= det;
    }

    // 3. Una sola IP con cuenta c vs sketch vacio => Lb ~ c
    //    Con una IP, y = c*C_{.,i}, asi que Lb/c = mediana_j |C_ji| (media ~1, desv ~ pi/(2 sqrt k)).
    {
        printf("[3] una IP con cuenta c vs sketch vacio, 200 semillas por celda:\n");
        printf("    %-4s %-9s %-9s %-9s %-9s %-9s %-6s\n", "k", "c", "media", "desv", "pi/2sqrtk", "min..max", "ok");
        const int R = 200;
        for (uint32_t kk : {32u, 128u, 512u}) {
            for (double c : {1.0, 1000.0, 1e6}) {
                double s1 = 0, s2 = 0, mn = 1e300, mx = 0;
                for (int r = 0; r < R; ++r) {
                    Sketch A = Inicializar(kk, 1000 + r), E = Inicializar(kk, 1000 + r);
                    Actualizar(A, 12345, c);
                    double v = EstimarDistancia(A, E) / c;
                    s1 += v; s2 += v * v; mn = std::min(mn, v); mx = std::max(mx, v);
                }
                double mu = s1 / R, sd = std::sqrt(s2 / R - mu * mu);
                double teo = M_PI / (2 * std::sqrt((double)kk));
                bool good = std::fabs(mu - 1) < 4 * teo / std::sqrt((double)R) + 0.02 &&
                            sd > 0.7 * teo && sd < 1.4 * teo;
                ok &= good;
                printf("    %-4u %-9.0f %-9.4f %-9.4f %-9.4f %.2f..%.2f  %s\n", kk, c, mu, sd, teo, mn, mx, good ? "OK" : "FALLA");
            }
        }
        // Un sketch con una IP cuenta c, contra otro con la misma IP pero cuenta c (distancia 0)
        Sketch A = Inicializar(k, sigma), Bs = Inicializar(k, sigma);
        Actualizar(A, 99, 5); Actualizar(Bs, 99, 5);
        printf("    misma IP, misma cuenta en ambos: Lb = %.3g (esperado 0)\n", EstimarDistancia(A, Bs));
        ok &= EstimarDistancia(A, Bs) == 0;
    }

    printf("\nRESULTADO GLOBAL: %s\n", ok ? "TODO OK" : "HAY FALLAS");
    return ok ? 0 : 1;
}
