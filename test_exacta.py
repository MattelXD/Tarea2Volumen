#!/usr/bin/env python3
"""Prueba de la referencia exacta (Actividad 1.3).

1. Genera una traza binaria sintetica (mismo layout supuesto de trace.hpp), con
   huecos de tiempo (intervalos vacios) y un ultimo intervalo incompleto.
2. Calcula Nq, Lq, rq con un codigo independiente (Python puro, Counter).
3. Ejecuta ./exacta y compara fila por fila.

Uso: python3 test_exacta.py [T=10]
"""
import csv, math, random, struct, subprocess, sys
from collections import Counter

T = float(sys.argv[1]) if len(sys.argv) > 1 else 10.0
random.seed(7)
REG = struct.Struct("<QIIHHHBB")  # ts_us,src,dst,sport,dport,len,proto,flags = 24 B
assert REG.size == 24

# --- traza sintetica: 95 s con un hueco entre 40 y 62 s, tiempos ordenados
ips = [random.getrandbits(32) for _ in range(2000)]
pesos = [1.0 / (i + 1) for i in range(len(ips))]
pk = []
t = 1_000.0
while t < 1095.0:
    t += random.expovariate(300.0)
    if 1040.0 < t < 1062.0:
        t = 1062.0
    dst = random.choices(ips, pesos)[0] if t < 1070 else random.choices(ips[500:], pesos[500:])[0]
    pk.append((t, dst))
with open("sintetica.bin", "wb") as f:
    for t, dst in pk:
        f.write(REG.pack(round(t * 1e6), 1, dst, 1234, 80, 100, 6, 0))

# --- referencia independiente
Tus = round(T * 1e6)
pk = [(round(t * 1e6), d) for t, d in pk]  # microsegundos enteros, como en el binario
t0 = pk[0][0]
tablas = {}
for t, dst in pk:
    q = max(1, -(-(t - t0) // Tus))  # ceil entero: (t0+(q-1)T, t0+qT]; primero -> 1
    tablas.setdefault(q, Counter())[dst] += 1
D = (pk[-1][0] - t0) / 1e6
Q = -(-(pk[-1][0] - t0) // Tus)
esp = []
for q in range(2, Q):  # cerrados: 2..Q-1  => Q-2 comparaciones
    a, p = tablas.get(q, Counter()), tablas.get(q - 1, Counter())
    L = sum(abs(a[i] - p[i]) for i in set(a) | set(p))
    Na, Np = sum(a.values()), sum(p.values())
    esp.append((q, Na, Np, L, L / (Na + Np) if Na + Np else float("nan"), len(a)))

# --- ejecutar C++ y comparar
res = subprocess.run(["./exacta", "sintetica.bin", str(T), "salida_test.csv"],
                     capture_output=True, text=True)
print(res.stderr)
filas = list(csv.DictReader(open("salida_test.csv")))
ok = len(filas) == len(esp) == Q - 2
for f, e in zip(filas, esp):
    ok &= (int(f["q"]), int(f["Nq"]), int(f["Nq_ant"]), int(f["Lq"]), int(f["distintas_q"])) == \
          (e[0], e[1], e[2], e[3], e[5])
    r_c, r_p = float(f["rq"]), e[4]
    ok &= (math.isnan(r_c) and math.isnan(r_p)) or abs(r_c - r_p) < 1e-8
    assert 0 <= r_p <= 1 or math.isnan(r_p)
    assert abs(e[1] - e[2]) <= e[3] <= e[1] + e[2]  # |Nq-Nq-1| <= Lq <= Nq+Nq-1
print(f"T={T:.0f}s: Q={Q}, filas C++={len(filas)}, filas Python={len(esp)}, "
      f"intervalos vacios={sum(1 for e in esp if e[1]==0)}")
print("RESULTADO:", "OK, coincide exactamente" if ok else "FALLA")
sys.exit(0 if ok else 1)
