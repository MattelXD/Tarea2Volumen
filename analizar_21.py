#!/usr/bin/env python3
"""analizar_21.py -- Tablas y figuras de la Actividad 2.1.
Uso: python3 analizar_21.py [dir_resultados]   (por defecto resultados/act21)
Genera en el mismo directorio:
  tabla_error.csv / .md   error medio, p95, desv(Lhat/L), pi/(2 sqrt k), memoria, por (T,k)
  tabla_cache.csv / .md   phi_B y throughput por B
  fig_error_vs_k.png      error relativo y desv vs k, con la curva teorica
  fig_r.png               r exacto y estimado, un panel por T
"""
import glob, math, os, re, sys
import numpy as np, pandas as pd
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt

D = sys.argv[1] if len(sys.argv) > 1 else "resultados/act21"
B_ERR = 4096  # cache usado en las corridas de error (memoria = 2k doubles + 16*B)

# ---- cargar exactos y sketches
exacto = {}
for f in glob.glob(f"{D}/exacto_T*.csv"):
    T = int(re.search(r"exacto_T(\d+)\.csv", f).group(1))
    exacto[T] = pd.read_csv(f)
filas = []
for f in glob.glob(f"{D}/sk_T*_k*_s*.csv"):
    T, k, s = map(int, re.search(r"sk_T(\d+)_k(\d+)_s(\d+)\.csv", f).groups())
    if T not in exacto: continue
    sk = pd.read_csv(f)
    m = sk.merge(exacto[T][["q", "Nq", "Nq_ant", "Lq", "rq"]], on="q", suffixes=("", "_ex"))
    assert (m["Nq"] == m["Nq_ex"]).all(), f"N no coincide en {f}"   # coherencia sketch/exacto
    m["T"], m["k"], m["s"] = T, k, s
    filas.append(m)
df_all = pd.concat(filas, ignore_index=True)
for c in ("Lhat", "rhat", "Lq", "rq"):
    df_all[c] = pd.to_numeric(df_all[c], errors="coerce")
df = df_all[df_all["Lq"] > 0].copy()              # error relativo solo definido con L > 0
df["ratio"] = df["Lhat"] / df["Lq"]
df["err"] = (df["Lhat"] - df["Lq"]).abs() / df["Lq"]

# ---- memoria de la tabla exacta (RSS real si hay /usr/bin/time, si no estimacion)
def mem_exacta(T):
    try:
        txt = open(f"{D}/exacto_T{T}.log").read()
        m = re.search(r"Maximum resident set size \(kbytes\): (\d+)", txt)
        if m: return int(m.group(1)) / 1024.0, "RSS medido"
        m = re.search(r"pico (\d+) entradas", txt)
        return int(m.group(1)) * 40 / 2**20, "estimada (40 B/entrada)"
    except FileNotFoundError:
        return float("nan"), "n/d"

rows = []
for (T, k), g in df.groupby(["T", "k"]):
    me, tipo = mem_exacta(T)
    mem_sk = (2 * k * 8 + B_ERR * 16) / 1024
    rows.append(dict(T=T, k=k, n_comparaciones=g["q"].nunique(), semillas=g["s"].nunique(),
                     err_medio=g["err"].mean(), err_p95=g["err"].quantile(0.95),
                     desv_ratio=g["ratio"].std(ddof=1), pi_2sqrtk=math.pi / (2 * math.sqrt(k)),
                     mem_sketch_KiB=mem_sk, mem_exacta_MiB=me, mem_exacta_tipo=tipo))
tab = pd.DataFrame(rows).sort_values(["T", "k"])
tab.to_csv(f"{D}/tabla_error.csv", index=False)
open(f"{D}/tabla_error.md", "w").write(tab.to_markdown(index=False, floatfmt=".4g"))
print(tab.to_string(index=False))

# ---- tabla del cache
cr = []
for f in sorted(glob.glob(f"{D}/cache_B*.log")):
    txt = open(f).read()
    m = re.search(r"B=(\d+)\s+phi_B=([\d.]+)\s+throughput=(\d+) paq/s", txt)
    if m: cr.append(dict(B=int(m.group(1)), phi_B=float(m.group(2)), throughput_paq_s=int(m.group(3))))
if cr:
    tc = pd.DataFrame(cr)
    tc = pd.concat([tc[tc["B"] > 0].sort_values("B"), tc[tc["B"] == 0]])
    tc["B"] = tc["B"].astype(object).replace(0, "sin cache")
    tc.to_csv(f"{D}/tabla_cache.csv", index=False)
    open(f"{D}/tabla_cache.md", "w").write(tc.to_markdown(index=False, floatfmt=".4g"))
    print(tc.to_string(index=False))

# ---- figura: error y desviacion vs k
Ts = sorted(tab["T"].unique())
exacto = {T: exacto[T] for T in Ts}
fig, ax = plt.subplots(1, 2, figsize=(10, 4))
kk = np.array(sorted(tab["k"].unique()))
for T in Ts:
    t = tab[tab["T"] == T]
    ax[0].plot(t["k"], t["err_medio"], "o-", label=f"T={T} s (media)")
    ax[1].plot(t["k"], t["desv_ratio"], "o-", label=f"T={T} s")
for a in ax:
    a.plot(kk, math.pi / (2 * np.sqrt(kk)), "k--", label=r"$\pi/(2\sqrt{k})$")
    a.set_xscale("log", base=2); a.set_yscale("log"); a.set_xticks(kk); a.set_xticklabels(kk)
    a.set_xlabel("k"); a.grid(alpha=.3); a.legend(fontsize=8)
ax[0].set_ylabel(r"error relativo medio $|\hat L-L|/L$"); ax[1].set_ylabel(r"desv. est. de $\hat L/L$")
plt.tight_layout(); plt.savefig(f"{D}/fig_error_vs_k.png", dpi=150); plt.close()

# ---- figura: r exacto y estimado (k maximo), un panel por T
kmax = df_all["k"].max()
fig, axs = plt.subplots(len(Ts), 1, figsize=(9, 2.6 * len(Ts)), sharex=True)
axs = np.atleast_1d(axs)
for a, T in zip(axs, Ts):
    ex = exacto[T]; t_min = (ex["q"] - 0.5) * T / 60
    a.plot(t_min, ex["rq"], "k-", lw=1.6, label="r exacto")
    g = df_all[(df_all["T"] == T) & (df_all["k"] == kmax)]
    agg = g.groupby("q")["rhat"].agg(["mean", "min", "max"]).reindex(ex["q"]).astype(float)
    a.plot(t_min, agg["mean"].to_numpy(), "r.-", lw=1, label=f"r estimado (k={kmax}, media de semillas)")
    a.fill_between(t_min.to_numpy(), agg["min"].to_numpy(), agg["max"].to_numpy(), color="r", alpha=.2, label="min-max entre semillas")
    a.set_ylabel(f"T={T} s"); a.set_ylim(0, 1); a.grid(alpha=.3)
axs[0].legend(fontsize=13, ncol=3, loc="upper center", bbox_to_anchor=(.5, 1.3))
axs[-1].set_xlabel("minutos desde el inicio de la traza (centro del intervalo)")
plt.tight_layout(); plt.savefig(f"{D}/fig_r.png", dpi=150); plt.close()
print("listo ->", D)
