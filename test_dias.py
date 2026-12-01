#!/usr/bin/env python3
"""test_dias.py -- Prueba de exacta_dias, cambio --guardar y comparar_dias con trazas sinteticas.
Genera 3 trazas (A, B parecidas; C con un 'ataque': pocas IPs reciben mucho UDP de muchas fuentes),
verifica exacta_dias contra un calculo independiente en Python, y comprueba que el sketch estima
razonablemente. Uso: python3 test_dias.py   (requiere haber compilado: make)
"""
import csv, math, random, struct, subprocess, sys
from collections import Counter
REG = struct.Struct("<QIIHHHBB")
T = 20.0; Tus = 20_000_000

def gen(ruta, semilla, ataque=False, dur=130.0, rate=700.0):
    rnd = random.Random(semilla)
    pool = [0x0A000000 + i for i in range(1, 3001)]
    w = [1.0 / (i + 1) for i in range(len(pool))]
    t = 1_600_000_000.0; pk = []
    victimas = [0xC0A80101, 0xC0A80102]
    while t < 1_600_000_000.0 + dur:
        t += rnd.expovariate(rate)
        if ataque and 40 < t - 1_600_000_000.0 < 100 and rnd.random() < 0.35:
            dst = rnd.choice(victimas); src = rnd.getrandbits(32); proto = 17; sp = rnd.randrange(1024, 65535); dp = 53; fl = 0
        else:
            dst = rnd.choices(pool, w)[0]; src = 0x0B000000 + rnd.randrange(500); proto = 6; sp = 40000; dp = 443; fl = 2
        pk.append((round(t * 1e6), src, dst, sp, dp, 100, proto, fl))
    with open(ruta, "wb") as f:
        for r in pk: f.write(REG.pack(*r))
    return pk

def tablas(pk):
    t0 = pk[0][0]; iv = {}; tot = Counter()
    for r in pk:
        q = max(1, -(-(r[0] - t0) // Tus)); iv.setdefault(q, Counter())[r[2]] += 1; tot[r[2]] += 1
    Q = -(-(pk[-1][0] - t0) // Tus)
    return iv, tot, Q

def l1(a, b): return sum(abs(a[i] - b[i]) for i in set(a) | set(b))

def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode: print(r.stderr); sys.exit(1)
    return r.stderr

pa, pb, pc = gen("dA.bin", 1), gen("dB.bin", 2), gen("dC.bin", 3, ataque=True)
ok = True
for nombre, (x, y), (px, py) in [("AB", ("dA.bin", "dB.bin"), (pa, pb)), ("AC", ("dA.bin", "dC.bin"), (pa, pc))]:
    # exacta_dias
    run(["./exacta_dias", x, y, "-T", str(int(T)), "-o", f"ex_{nombre}", "--top", "5"])
    ia, ta, Qa = tablas(px); ib, tb, Qb = tablas(py)
    esp = [(q, sum(ia[q].values()), sum(ib[q].values()), l1(ia[q], ib[q])) for q in range(1, min(Qa, Qb))]
    filas = list(csv.DictReader(open(f"ex_{nombre}_intervalos.csv")))
    ok &= len(filas) == len(esp) and all((int(f["q"]), int(f["NA"]), int(f["NB"]), int(f["L"])) == e for f, e in zip(filas, esp))
    tot = list(csv.DictReader(open(f"ex_{nombre}_total.csv")))[0]
    Lt = l1(ta, tb)
    ok &= int(tot["L"]) == Lt and int(tot["NA"]) == len(px) and int(tot["NB"]) == len(py)
    top = list(csv.DictReader(open(f"ex_{nombre}_top.csv")))
    mejor = sorted(set(ta) | set(tb), key=lambda i: (-abs(ta[i] - tb[i]), i))[:5]
    ok &= [int(f["diff"]) for f in top] == [abs(ta[i] - tb[i]) for i in mejor]
    print(f"{nombre}: exacta_dias vs Python -> intervalos={len(esp)}, L total={Lt}, top1 diff={top[0]['diff']} ({top[0]['ip']})")
    # sketch: mismo sigma
    for d, p in (("A", x), ("B", y)):
        run(["./cambio", p, "-T", str(int(T)), "-k", "512", "-s", "7", "-B", "1024", "--guardar", f"sk_{nombre}_{d}.bin", "-o", "/dev/null"])
    run(["./comparar_dias", f"sk_{nombre}_A.bin", f"sk_{nombre}_B.bin", f"skc_{nombre}"])
    skt = list(csv.DictReader(open(f"skc_{nombre}_total.csv")))[0]
    err = abs(float(skt["Lhat"]) - Lt) / Lt
    sk_iv = list(csv.DictReader(open(f"skc_{nombre}_intervalos.csv")))
    ok &= len(sk_iv) == len(esp) and err < 0.35
    print(f"    sketch total: Lhat={float(skt['Lhat']):.0f} vs L={Lt} (err {err:.3f}); intervalos comparados={len(sk_iv)}")
# semillas distintas: debe rechazarse sin la bandera y dar un resultado sin sentido con ella
run(["./cambio", "dB.bin", "-T", str(int(T)), "-k", "512", "-s", "8", "-B", "1024", "--guardar", "sk_AB_B8.bin", "-o", "/dev/null"])
r = subprocess.run(["./comparar_dias", "sk_AB_A.bin", "sk_AB_B8.bin", "skd"], capture_output=True, text=True)
ok &= r.returncode != 0
run(["./comparar_dias", "sk_AB_A.bin", "sk_AB_B8.bin", "skd", "--permitir-sigma-distinta"])
Lt = l1(tablas(pa)[1], tablas(pb)[1]); sd = list(csv.DictReader(open("skd_total.csv")))[0]
print(f"semillas distintas: Lhat={float(sd['Lhat']):.0f} vs L={Lt}  (cociente {float(sd['Lhat'])/Lt:.2f}; igual semilla daba ~1)")
print("RESULTADO:", "OK" if ok else "FALLA"); sys.exit(0 if ok else 1)
