#!/usr/bin/env bash
# experimentos_21.sh -- Actividad 2.1 (intervalos consecutivos, traza del dia 26).
# Uso: ./experimentos_21.sh [traza26.bin] [dir_salida]
# Variables opcionales: TS="10 30 60 120"  KS="32 128 512"  SEMILLAS="1 2 3 4 5"  NPROC=4
set -euo pipefail
TRAZA=${1:-traza26.bin}
OUT=${2:-resultados/act21}
TS=${TS:-"10 30 60 120"}
KS=${KS:-"32 128 512"}
SEMILLAS=${SEMILLAS:-"1 2 3 4 5"}
NPROC=${NPROC:-$(nproc)}          # corridas en paralelo (solo las de error, NO las de throughput)
B_ERR=${B_ERR:-4096}              # tamano de cache usado en los experimentos de error
mkdir -p "$OUT"
make -s exacta cambio

# 1) Referencia exacta: una vez por T (no depende de k ni de la semilla).
#    /usr/bin/time -v da la memoria residente real de la tabla hash.
for T in $TS; do
  echo "[exacta] T=$T"
  /usr/bin/time -v ./exacta "$TRAZA" "$T" "$OUT/exacto_T$T.csv" 2> "$OUT/exacto_T$T.log" || \
    ./exacta "$TRAZA" "$T" "$OUT/exacto_T$T.csv" 2> "$OUT/exacto_T$T.log"
done

# 2) Sketch: todas las combinaciones (T, k, semilla), en paralelo. Sin --exacto: el exacto ya esta.
for T in $TS; do for k in $KS; do for s in $SEMILLAS; do
  echo "./cambio $TRAZA -T $T -k $k -s $s -B $B_ERR -o $OUT/sk_T${T}_k${k}_s${s}.csv 2> $OUT/sk_T${T}_k${k}_s${s}.log"
done; done; done | xargs -P "$NPROC" -I{} sh -c "{}"

# 3) Efecto del cache: T=60, k=512. EN SERIE (sin otras corridas en paralelo) para que el
#    throughput sea comparable. Se usa --hasta-q 2 en todos (mismos paquetes); el caso sin cache
#    (-B 0) es lento y solo se mide sobre un tramo.
for B in 256 4096 65536 0; do
  echo "[cache] B=$B"
  ./cambio "$TRAZA" -T 60 -k 512 -s 1 -B "$B" --hasta-q 2 -o /dev/null 2> "$OUT/cache_B$B.log"
done
echo "listo -> $OUT. Siguiente: python3 analizar_21.py $OUT"
