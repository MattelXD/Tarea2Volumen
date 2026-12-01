// trace.hpp -- Lector de trazas binarias generadas por pcap2bin (Tarea 1).
//
// Formato del registro (24 bytes, little-endian, packed), segun pcap2bin.cpp:
//   offset  tipo      campo
//      0    uint64_t  ts_us   microsegundos desde epoch
//      8    uint32_t  src     IPv4 origen, orden de host
//     12    uint32_t  dst     IPv4 destino, orden de host
//     16    uint16_t  sport   (0 si no es TCP/UDP)
//     18    uint16_t  dport
//     20    uint16_t  len     largo en el cable
//     22    uint8_t   proto   6=TCP, 17=UDP, 1=ICMP
//     23    uint8_t   flags   b0 SYN, b1 ACK, b2 FIN, b3 RST, b4 sintetico, b5 IPv6
// Se asume una maquina little-endian (x86-64, ARM64), igual que pcap2bin.
#pragma once
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <type_traits>
#include <string>
#include <vector>

namespace tr {

#pragma pack(push, 1)
struct Pkt {
    uint64_t ts_us;
    uint32_t src, dst;
    uint16_t sport, dport, len;
    uint8_t proto, flags;
};
#pragma pack(pop)
static_assert(sizeof(Pkt) == 24, "el registro debe ocupar 24 bytes");

constexpr uint8_t F_SYN = 1, F_ACK = 2, F_FIN = 4, F_RST = 8, F_SYNTH = 16, F_IPV6 = 32;

// Lectura en bloques; llama f(const Pkt&) por paquete, en orden de archivo.
// Si f devuelve bool, devolver false detiene la lectura.
template <class F>
uint64_t leer(const std::string& ruta, F&& f) {
    FILE* fp = std::fopen(ruta.c_str(), "rb");
    if (!fp) throw std::runtime_error("no se pudo abrir " + ruta);
    const size_t BLK = 1 << 16;
    std::vector<Pkt> buf(BLK);
    uint64_t n = 0;
    size_t got;
    bool seguir = true;
    while (seguir && (got = std::fread(buf.data(), sizeof(Pkt), BLK, fp)) > 0) {
        for (size_t r = 0; r < got; ++r) {
            ++n;
            if constexpr (std::is_same_v<decltype(f(buf[0])), bool>) {
                if (!f(buf[r])) { seguir = false; break; }
            } else {
                f(buf[r]);
            }
        }
    }
    std::fclose(fp);
    return n;
}

}  // namespace tr
