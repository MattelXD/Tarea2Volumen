#!/usr/bin/env python3
"""analizar_22.py -- Tablas y figuras de la Actividad 2.2.   Uso: python3 analizar_22.py [dir]
Lee lo que deja experimentos_22.sh (por defecto resultados/act22) y escribe en el mismo directorio:
  tabla_22_totales.md   trazas completas: exacto vs sketch por semilla, Lhat vs |N-N|
  tabla_22_intervalos.md  error por intervalo (media, p95), r entre dias vs r consecutivo
  tabla_22_semillas.md  efecto de usar semillas distintas
  top_26_30.md, carac_26_30.md (y lo mismo para 25_26)  IPs que mas aportan y su caracterizacion
  fig_22_L.png, fig_22_r.png
"""
import glob, os, re, sys
import numpy as np, pandas as pd
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt

D = sys.argv[1] if len(sys.argv) > 1 else "resultados/act22"
P = lambda n: os.path.join(D, n)
rd = lambda n: pd.read_csv(P(n)) if os.path.exists(P(n)) else None
md = lambda df, n, fmt=".4g": open(P(n), "w").write(df.to_markdown(index=False, floatfmt=fmt))
semillas = sorted({int(m.group(1)) for f in glob.glob(P("sk_25_26_s*_total.csv"))
                   if (m := re.search(r"_s(\d+)_total", f))})
pares = [p for p in ("25_26", "26_30") if rd(f"exacto_{p}_total.csv") is not None]

# ---------------- trazas completas
filas = []
for p in pares:
    ex = rd(f"exacto_{p}_total.csv").iloc[0]
    for s in semillas:
        sk = rd(f"sk_{p}_s{s}_total.csv")
        if sk is None: continue
        sk = sk.iloc[0]
        filas.append(dict(par=p.replace("_", " vs "), semilla=s, N_A=int(ex.NA), N_B=int(ex.NB), L_exacto=int(ex.L),
                          L_sketch=sk.Lhat, error_rel=abs(sk.Lhat - ex.L) / ex.L, r_exacto=ex.r, r_sketch=sk.rhat,
                          absdif_N=int(ex.absdif_N), Lhat_sobre_absdifN=sk.Lhat / max(ex.absdif_N, 1),
                          L_sobre_absdifN=ex.L / max(ex.absdif_N, 1)))
if filas:
    t = pd.DataFrame(filas); md(t, "tabla_22_totales.md"); print(t.to_string(index=False))

# ---------------- por intervalo
cons = {}
for d in ("25", "26", "30"):
    g = glob.glob(P(f"consec_{d}_T*.csv"))
    if g: cons[d] = pd.read_csv(g[0])
rows, ivdf = [], {}
for p in pares:
    ex = rd(f"exacto_{p}_intervalos.csv")
    for s in semillas:
        sk = rd(f"sk_{p}_s{s}_intervalos.csv")
        if sk is None: continue
        m = sk.merge(ex, on="q", suffixes=("_sk", "_ex"))
        assert (m["NA_sk"] == m["NA_ex"]).all() and (m["NB_sk"] == m["NB_ex"]).all(), "N no coincide"
        m["err"] = (m["Lhat"] - m["L"]).abs() / m["L"]; m["ratio"] = m["Lhat"] / m["L"]
        ivdf[(p, s)] = m
        rows.append(dict(par=p.replace("_", " vs "), semilla=s, intervalos=len(m), err_medio=m["err"].mean(),
                         err_p95=m["err"].quantile(.95), desv_Lhat_sobre_L=m["ratio"].std(ddof=1),
                         r_entre_dias_medio=m["r"].mean()))
if rows:
    ti = pd.DataFrame(rows)
    ref = {f"consecutivos dia {d}": cons[d]["rq"].mean() for d in cons}
    md(ti, "tabla_22_intervalos.md")
    open(P("tabla_22_intervalos.md"), "a").write("\n\nr medio entre minutos consecutivos del mismo dia: " +
        "; ".join(f"{k} = {v:.4f}" for k, v in ref.items()) + "\n")
    print(ti.to_string(index=False)); print(ref)

# ---------------- semillas distintas
sd, ex = rd("skdist_25_26_total.csv"), rd("exacto_25_26_total.csv")
if sd is not None and ex is not None:
    s0 = sd.iloc[0]; e0 = ex.iloc[0]
    t = pd.DataFrame([dict(sigma_A=int(s0.sigmaA), sigma_B=int(s0.sigmaB), L_exacto=int(e0.L), L_sketch=s0.Lhat,
                           cociente=s0.Lhat / e0.L, N_A_mas_N_B=int(e0.NA + e0.NB), r_sketch=s0.rhat, r_exacto=e0.r)])
    md(t, "tabla_22_semillas.md"); print(t.to_string(index=False))

# ---------------- IPs que mas aportan y caracterizacion
for p in pares:
    top, car = rd(f"exacto_{p}_top.csv"), rd(f"exacto_{p}_carac.csv")
    if top is not None: md(top, f"top_{p}.md", ".5g")
    if car is not None:
        car = car.copy()
        car["traza"] = car["traza"].map({"A": p.split("_")[0], "B": p.split("_")[1]})
        md(car, f"carac_{p}.md", ".4g")

# ---------------- figuras
if ivdf:
    fig, ax = plt.subplots(1, len(pares), figsize=(6 * len(pares), 4), squeeze=False)
    for a, p in zip(ax[0], pares):
        k = [(pp, s) for (pp, s) in ivdf if pp == p]
        if not k: continue
        m0 = ivdf[k[0]]
        a.plot(m0["q"], m0["L"], "k-", lw=2, label="L exacto")
        for key in k: a.plot(ivdf[key]["q"], ivdf[key]["Lhat"], ".--", label=f"sketch (semilla {key[1]})")
        a.plot(m0["q"], (m0["NA_ex"] - m0["NB_ex"]).abs(), "g:", label="|N_A - N_B|")
        a.set_title(p.replace("_", " vs ")); a.set_xlabel("intervalo q (minuto desde el inicio)"); a.set_ylabel("L por intervalo")
        a.grid(alpha=.3); a.legend(fontsize=8)
    plt.tight_layout(); plt.savefig(P("fig_22_L.png"), dpi=150); plt.close()

    fig, a = plt.subplots(figsize=(8, 4.6))
    estilos = [dict(marker="o", ms=9, color="tab:blue", zorder=3),
               dict(marker="x", ms=8, mew=2, color="tab:orange", zorder=4)]
    for p, est in zip(pares, estilos):
        e = rd(f"exacto_{p}_intervalos.csv")
        a.plot(e["q"], e["r"], linestyle="-", lw=1.2, clip_on=False,
               label=f"r entre dias {p.replace('_',' vs ')}", **est)
    for d, c in cons.items(): a.plot(c["q"], c["rq"], "--", alpha=.8, label=f"r consecutivo, dia {d}")
    a.set_xlabel("intervalo q"); a.set_ylabel("r"); a.set_ylim(0, 1.08); a.set_yticks(np.arange(0, 1.01, .2))
    a.grid(alpha=.3)
    a.legend(fontsize=8, loc="upper center", bbox_to_anchor=(.5, -0.18), ncol=3)
    plt.tight_layout(); plt.savefig(P("fig_22_r.png"), dpi=150, bbox_inches="tight"); plt.close()
print("listo ->", D)
