#!/usr/bin/env bash
# experimentos_22.sh -- Actividad 2.2 (comparacion entre dias).
# Uso: ./experimentos_22.sh traza25.bin traza26.bin traza30.bin [dir_salida]
# Variables opcionales: T=60  K=512  B=4096  SEMILLAS="42 43"  NPROC=$(nproc)
#   SEMILLAS: cada traza se procesa con cada semilla. Las comparaciones validas usan la MISMA
#   semilla en ambos dias. El experimento de "semillas distintas" usa el dia 25 con la 1a semilla
#   contra el dia 26 con la 2a (por eso hacen falta al menos 2).
set -euo pipefail
T25=${1:?traza25.bin}; T26=${2:?traza26.bin}; T30=${3:?traza30.bin}
OUT=${4:-resultados/act22}
T=${T:-60}; K=${K:-512}; B=${B:-4096}
SEMILLAS=${SEMILLAS:-"42 43"}
NPROC=${NPROC:-$(nproc)}
read -r S1 S2 _ <<< "$SEMILLAS"
mkdir -p "$OUT"
make -s cambio comparar_dias exacta_dias exacta

# 1) Sketches por intervalo de cada dia y semilla (en paralelo).
for s in $SEMILLAS; do for d in 25 26 30; do
  eval "tr=\$T$d"
  echo "./cambio $tr -T $T -k $K -s $s -B $B --guardar $OUT/sk${d}_s${s}.bin -o /dev/null 2> $OUT/sk${d}_s${s}.log"
done; done | xargs -P "$NPROC" -I{} sh -c "{}"

# 2) Referencia exacta entre dias + ranking de IPs + caracterizacion (una vez por par).
./exacta_dias "$T25" "$T26" -T "$T" --top 20 -o "$OUT/exacto_25_26" 2> "$OUT/exacto_25_26.log"
./exacta_dias "$T26" "$T30" -T "$T" --top 20 -o "$OUT/exacto_26_30" 2> "$OUT/exacto_26_30.log"

# 3) Referencia exacta de minutos consecutivos dentro de cada dia (para comparar r).
./exacta "$T25" "$T" "$OUT/consec_25_T$T.csv" 2> "$OUT/consec_25.log"
./exacta "$T26" "$T" "$OUT/consec_26_T$T.csv" 2> "$OUT/consec_26.log"
./exacta "$T30" "$T" "$OUT/consec_30_T$T.csv" 2> "$OUT/consec_30.log"

# 4) Comparacion con sketches: misma semilla en ambos dias.
for s in $SEMILLAS; do
  ./comparar_dias "$OUT/sk25_s$s.bin" "$OUT/sk26_s$s.bin" "$OUT/sk_25_26_s$s" 2> "$OUT/sk_25_26_s$s.log"
  ./comparar_dias "$OUT/sk26_s$s.bin" "$OUT/sk30_s$s.bin" "$OUT/sk_26_30_s$s" 2> "$OUT/sk_26_30_s$s.log"
done

# 5) Semillas distintas para cada dia (dia 25 con S1, dia 26 con S2): sin sentido, a proposito.
./comparar_dias "$OUT/sk25_s$S1.bin" "$OUT/sk26_s$S2.bin" "$OUT/skdist_25_26" \
    --permitir-sigma-distinta 2> "$OUT/skdist_25_26.log"
echo "listo -> $OUT. Siguiente: python3 analizar_22.py $OUT"
