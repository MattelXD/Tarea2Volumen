// exacta_dias.cpp -- Actividad 2.2, referencia exacta entre dos trazas.
//
// Para dos trazas A y B (clave = IP de destino, intervalos de largo T desde el t0 propio de
// cada traza, de modo que el intervalo q es "el mismo minuto desde el inicio" en ambas):
//   1) por intervalo: Nq(A), Nq(B), L_q = ||xA_q - xB_q||_1 exacto y r_q,
//      solo para q cerrado en ambas trazas (q <= min(QA,QB)-1);
//   2) trazas completas (TODOS los paquetes, incluido el ultimo intervalo, igual que la
//      suma de sketches de comparar_dias): N, L y r;
//   3) las IPs de destino que mas aportan a L (|a_i - b_i|), con su participacion;
//   4) caracterizacion de ese trafico en cada traza con los campos del registro:
//      protocolo, puertos, banderas TCP, largo, fuentes distintas.
//
// Uso: ./exacta_dias A.bin B.bin -T 60 -o <prefijo> [--top 20]
// Salidas: <prefijo>_intervalos.csv  q,NA,NB,L,r
//          <prefijo>_total.csv       NA,NB,L,r,absdif_N,distintas_A,distintas_B,solo_A,solo_B
//          <prefijo>_top.csv         rank,ip,a,b,diff,share,share_acum,solo_en
//          <prefijo>_carac.csv       una fila por (traza, IP del top)
//
// Memoria: por intervalo se guarda un vector ordenado (ip,cuenta) de 8 B por IP distinta,
// no una tabla hash, para que ambas trazas quepan juntas en memoria.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include "trace.hpp"

using Par = std::pair<uint32_t, uint32_t>;   // (ip, cuenta)
using Vec = std::vector<Par>;                // ordenado por ip

struct Dia {
    std::string ruta;
    uint64_t t0 = 0, tlast = 0, npk = 0, Ntot = 0;
    std::vector<Vec> iv;          // iv[q-1]
    std::vector<uint64_t> N;      // paquetes por intervalo
    Vec total;                    // cuentas de la traza completa
};

static Vec ordenar(const std::unordered_map<uint32_t, uint32_t>& m) {
    Vec v(m.begin(), m.end());
    std::sort(v.begin(), v.end());
    return v;
}

// L1 entre dos vectores ordenados por ip (union de claves).
static uint64_t l1(const Vec& a, const Vec& b) {
    uint64_t L = 0;
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i].first == b[j].first) {
            L += a[i].second > b[j].second ? a[i].second - b[j].second : b[j].second - a[i].second;
            ++i; ++j;
        } else if (a[i].first < b[j].first) L += a[i++].second;
        else L += b[j++].second;
    }
    while (i < a.size()) L += a[i++].second;
    while (j < b.size()) L += b[j++].second;
    return L;
}

static void procesar(Dia& d, uint64_t Tus) {
    std::unordered_map<uint32_t, uint32_t> cur, glob;
    uint64_t q = 1, Ncur = 0;
    bool primero = true;
    auto cerrar = [&]() {
        d.iv.push_back(ordenar(cur)); d.N.push_back(Ncur);
        cur.clear(); Ncur = 0; ++q;
    };
    d.npk = tr::leer(d.ruta, [&](const tr::Pkt& p) {
        if (primero) { d.t0 = p.ts_us; primero = false; }
        d.tlast = p.ts_us;
        while (p.ts_us > d.t0 + q * Tus) cerrar();   // mismo criterio que Algoritmo 2 / exacta
        ++cur[p.dst]; ++glob[p.dst]; ++Ncur;
    });
    cerrar();                                        // el ultimo intervalo tambien se guarda
    d.total = ordenar(glob);
    for (uint64_t n : d.N) d.Ntot += n;
}

static std::string ip_str(uint32_t ip) {
    char b[32];
    std::snprintf(b, sizeof b, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    return b;
}

// ---- caracterizacion del trafico dirigido a un conjunto de IPs
struct Carac {
    uint64_t pk = 0, bytes = 0, tcp = 0, udp = 0, icmp = 0, otro = 0, syn = 0, ack = 0, fin = 0, rst = 0;
    std::unordered_map<uint16_t, uint64_t> dport, sport;
    std::unordered_set<uint32_t> srcs;
    bool srcs_cap = false;
};
static const size_t CAP_SRCS = 500000;

static std::string top3(const std::unordered_map<uint16_t, uint64_t>& m, uint64_t tot) {
    std::vector<std::pair<uint64_t, uint16_t>> v;
    for (auto& kv : m) v.push_back({kv.second, kv.first});
    std::sort(v.rbegin(), v.rend());
    std::string s;
    for (size_t i = 0; i < 3; ++i) {
        char b[48];
        if (i < v.size()) std::snprintf(b, sizeof b, "%u,%.4f", v[i].second, tot ? double(v[i].first) / tot : 0.0);
        else std::snprintf(b, sizeof b, "-,0");
        s += (i ? "," : "");
        s += b;
    }
    return s;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "uso: %s A.bin B.bin -T seg -o <prefijo> [--top M]\n", argv[0]);
        return 1;
    }
    std::string rA = argv[1], rB = argv[2], pre = "exacto_dias";
    double T = 60; size_t M = 20;
    for (int a = 3; a < argc; ++a) {
        std::string o = argv[a];
        auto sig = [&]() -> const char* { if (a + 1 >= argc) { std::fprintf(stderr, "falta valor para %s\n", o.c_str()); std::exit(1); } return argv[++a]; };
        if (o == "-T") T = std::atof(sig());
        else if (o == "-o") pre = sig();
        else if (o == "--top") M = (size_t)std::atoi(sig());
        else { std::fprintf(stderr, "opcion desconocida: %s\n", o.c_str()); return 1; }
    }
    const uint64_t Tus = (uint64_t)std::llround(T * 1e6);

    Dia A, B; A.ruta = rA; B.ruta = rB;
    procesar(A, Tus); procesar(B, Tus);
    for (Dia* d : {&A, &B}) {
        const uint64_t dus = d->tlast > d->t0 ? d->tlast - d->t0 : 0;
        std::fprintf(stderr, "%s: %llu paquetes, D=%.3f s, Q=%zu intervalos (ceil(D/T)=%llu), %zu IPs distintas\n",
                     d->ruta.c_str(), (unsigned long long)d->npk, dus / 1e6, d->iv.size(),
                     (unsigned long long)((dus + Tus - 1) / Tus), d->total.size());
    }

    // ---- 1) por intervalo, solo cerrados en ambas (q <= min(Q)-1)
    FILE* fi = std::fopen((pre + "_intervalos.csv").c_str(), "w");
    if (!fi) { std::perror("intervalos"); return 1; }
    std::fprintf(fi, "q,NA,NB,L,r\n");
    const size_t cerrados = std::min(A.iv.size(), B.iv.size()) - 1;
    for (size_t i = 0; i < cerrados; ++i) {
        const uint64_t L = l1(A.iv[i], B.iv[i]), den = A.N[i] + B.N[i];
        std::fprintf(fi, "%zu,%llu,%llu,%llu,%.9f\n", i + 1, (unsigned long long)A.N[i],
                     (unsigned long long)B.N[i], (unsigned long long)L, den ? double(L) / den : std::nan(""));
    }
    std::fclose(fi);
    std::fprintf(stderr, "intervalos cerrados en ambas trazas: %zu\n", cerrados);

    // ---- 2) y 3) trazas completas + contribuciones por IP
    struct Contrib { uint64_t diff; uint32_t ip, a, b; };
    std::vector<Contrib> cs;
    cs.reserve(A.total.size() + B.total.size());
    uint64_t L = 0, solo_A = 0, solo_B = 0;
    {
        size_t i = 0, j = 0;
        const Vec &a = A.total, &b = B.total;
        auto push = [&](uint32_t ip, uint32_t ca, uint32_t cb) {
            uint64_t d = ca > cb ? ca - cb : cb - ca;
            L += d; cs.push_back({d, ip, ca, cb});
        };
        while (i < a.size() || j < b.size()) {
            if (j >= b.size() || (i < a.size() && a[i].first < b[j].first)) { push(a[i].first, a[i].second, 0); ++solo_A; ++i; }
            else if (i >= a.size() || b[j].first < a[i].first) { push(b[j].first, 0, b[j].second); ++solo_B; ++j; }
            else { push(a[i].first, a[i].second, b[j].second); ++i; ++j; }
        }
    }
    const uint64_t den = A.Ntot + B.Ntot;
    FILE* ft = std::fopen((pre + "_total.csv").c_str(), "w");
    std::fprintf(ft, "NA,NB,L,r,absdif_N,distintas_A,distintas_B,solo_A,solo_B\n");
    std::fprintf(ft, "%llu,%llu,%llu,%.9f,%llu,%zu,%zu,%llu,%llu\n", (unsigned long long)A.Ntot,
                 (unsigned long long)B.Ntot, (unsigned long long)L, den ? double(L) / den : std::nan(""),
                 (unsigned long long)(A.Ntot > B.Ntot ? A.Ntot - B.Ntot : B.Ntot - A.Ntot), A.total.size(),
                 B.total.size(), (unsigned long long)solo_A, (unsigned long long)solo_B);
    std::fclose(ft);
    std::fprintf(stderr, "trazas completas: NA=%llu NB=%llu  L=%llu  r=%.4f  |NA-NB|=%llu\n",
                 (unsigned long long)A.Ntot, (unsigned long long)B.Ntot, (unsigned long long)L,
                 double(L) / den, (unsigned long long)(A.Ntot > B.Ntot ? A.Ntot - B.Ntot : B.Ntot - A.Ntot));

    M = std::min(M, cs.size());
    std::partial_sort(cs.begin(), cs.begin() + M, cs.end(), [](const Contrib& x, const Contrib& y) {
        return x.diff != y.diff ? x.diff > y.diff : x.ip < y.ip; });
    FILE* fp = std::fopen((pre + "_top.csv").c_str(), "w");
    std::fprintf(fp, "rank,ip,a,b,diff,share,share_acum,solo_en\n");
    double acum = 0;
    std::unordered_set<uint32_t> topset;
    std::vector<uint32_t> topord;   // IPs del top en orden de ranking
    for (size_t r = 0; r < M; ++r) {
        const auto& c = cs[r];
        acum += double(c.diff) / L;
        std::fprintf(fp, "%zu,%s,%u,%u,%llu,%.6f,%.6f,%s\n", r + 1, ip_str(c.ip).c_str(), c.a, c.b,
                     (unsigned long long)c.diff, double(c.diff) / L, acum,
                     c.b == 0 ? "A" : (c.a == 0 ? "B" : "ambas"));
        topset.insert(c.ip); topord.push_back(c.ip);
    }
    std::fclose(fp);
    std::fprintf(stderr, "top %zu IPs de destino aportan %.1f %% de L\n", M, 100 * acum);
    cs.clear(); cs.shrink_to_fit();

    // ---- 4) caracterizacion: segunda pasada sobre cada traza, solo paquetes hacia el top
    FILE* fc = std::fopen((pre + "_carac.csv").c_str(), "w");
    std::fprintf(fc, "traza,ip,paquetes,bytes,len_medio,pct_tcp,pct_udp,pct_icmp,pct_otro,pct_syn,pct_ack,pct_fin,pct_rst,"
                     "fuentes_distintas,fuentes_truncado,dport1,pct_dport1,dport2,pct_dport2,dport3,pct_dport3,"
                     "sport1,pct_sport1,sport2,pct_sport2,sport3,pct_sport3\n");
    for (Dia* d : {&A, &B}) {
        std::unordered_map<uint32_t, Carac> cm;
        for (uint32_t ip : topset) cm[ip];
        tr::leer(d->ruta, [&](const tr::Pkt& p) {
            auto it = cm.find(p.dst);
            if (it == cm.end()) return;
            Carac& c = it->second;
            ++c.pk; c.bytes += p.len;
            if (p.proto == 6) ++c.tcp; else if (p.proto == 17) ++c.udp; else if (p.proto == 1) ++c.icmp; else ++c.otro;
            if (p.flags & tr::F_SYN) ++c.syn;
            if (p.flags & tr::F_ACK) ++c.ack;
            if (p.flags & tr::F_FIN) ++c.fin;
            if (p.flags & tr::F_RST) ++c.rst;
            ++c.dport[p.dport]; ++c.sport[p.sport];
            if (c.srcs.size() < CAP_SRCS) c.srcs.insert(p.src); else if (!c.srcs.count(p.src)) c.srcs_cap = true;
        });
        for (uint32_t ip : topord) {
            const Carac& c = cm[ip];
            const double n = c.pk ? double(c.pk) : 1.0;
            std::fprintf(fc, "%s,%s,%llu,%llu,%.1f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%zu,%d,%s,%s\n",
                         d == &A ? "A" : "B", ip_str(ip).c_str(), (unsigned long long)c.pk,
                         (unsigned long long)c.bytes, c.bytes / n, c.tcp / n, c.udp / n, c.icmp / n, c.otro / n,
                         c.syn / n, c.ack / n, c.fin / n, c.rst / n, c.srcs.size(), c.srcs_cap ? 1 : 0,
                         top3(c.dport, c.pk).c_str(), top3(c.sport, c.pk).c_str());
        }
    }
    std::fclose(fc);
    return 0;
}
