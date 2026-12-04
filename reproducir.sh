#!/usr/bin/env bash
# =============================================================================
# reproducir.sh -- Reproduce TODOS los resultados de la Tarea 2 (Actividades 1,
# 2.1 y 2.2) en un repositorio recien clonado, sin intervencion manual.
#
# Requisitos previos (ver README.md):
#   * g++ (C++17), make, gzip/zcat, python3 con venv + pip (o numpy, pandas,
#     matplotlib y tabulate ya instalados).
#   * Las trazas MAWI comprimidas en $TRAZAS_DIR (por defecto, la raiz del repo):
#         201801251400.pcap.gz   (jue 25 ene 2018)
#         201801261400.pcap.gz   (vie 26 ene 2018)
#         201801301400.pcap.gz   (mar 30 ene 2018)
#     Se descargan de https://mawi.wide.ad.jp/mawi/samplepoint-F/2018/
#
# Uso:
#     ./reproducir.sh                 # (o: bash reproducir.sh)
#     TRAZAS_DIR=/datos ./reproducir.sh
#
# Variables opcionales (todas tienen valor por defecto):
#     TRAZAS_DIR          carpeta con los .pcap.gz               (def.: .)
#     FORZAR_CONVERSION   1 = reconvertir aunque ya exista el .bin (def.: 0)
#     SEMILLAS_21         semillas de la Actividad 2.1            (def.: "1 2 3 4 5")
#     SEMILLAS_22         semillas de la Actividad 2.2 (>= 2)     (def.: "42 43")
#     NPROC               corridas en paralelo                    (def.: nproc)
#     TEST_SKETCHIO_PKTS  paquetes de la traza recortada con que se valida el
#                         guardado de sketches                    (def.: 1000000)
#
# Salidas: carpeta resultados/ (ver README.md, seccion 7). Ademas:
#     resultados/versiones.txt   versiones de las herramientas usadas
#     resultados/tiempos.txt     tiempo de cada paso 
#
# =============================================================================
set -euo pipefail
cd "$(dirname "$0")"                       # siempre desde la raiz del repositorio

TRAZAS_DIR=${TRAZAS_DIR:-.}
FORZAR_CONVERSION=${FORZAR_CONVERSION:-0}
SEMILLAS_21=${SEMILLAS_21:-"1 2 3 4 5"}
SEMILLAS_22=${SEMILLAS_22:-"42 43"}
NPROC=${NPROC:-$(nproc 2>/dev/null || echo 2)}
TEST_SKETCHIO_PKTS=${TEST_SKETCHIO_PKTS:-1000000}
RES=resultados
mkdir -p "$RES"
: > "$RES/tiempos.txt"

# ---- utilidades -------------------------------------------------------------
# paso "descripcion" funcion  : ejecuta la funcion, mide el tiempo y lo registra.
paso() {
    local nombre=$1 fn=$2 ini=$SECONDS
    echo; echo "==> $nombre"
    "$fn"
    echo "$nombre: $((SECONDS - ini)) s" | tee -a "$RES/tiempos.txt"
}
falta() { echo "ERROR: $*" >&2; exit 1; }

# Trazas: dia -> nombre del archivo MAWI (sin extension)
declare -A PCAP=( [25]=201801251400 [26]=201801261400 [30]=201801301400 )

# ---- 0. versiones -----------------------------------------------------------
paso_versiones() {
    {
        echo "fecha: $(date -u +%FT%TZ)"
        echo "sistema: $(uname -srm)"
        echo "nucleos: $(nproc 2>/dev/null || echo ?)"
        echo "g++: $(g++ --version | head -1)"
        echo "make: $(make --version | head -1)"
        echo "python3: $(python3 --version 2>&1)"
        echo "gzip: $(gzip --version 2>&1 | head -1)"
    } | tee "$RES/versiones.txt"
}

# ---- 1. entorno Python ------------------------------------------------------
# Si faltan las librerias, crea un entorno virtual local (venv/) con requirements.txt.
paso_python() {
    if python3 -c "import numpy, pandas, matplotlib, tabulate" 2>/dev/null; then
        echo "librerias de Python disponibles en el sistema"
    else
        [ -f requirements.txt ] || falta "faltan librerias de Python y no existe requirements.txt"
        echo "creando entorno virtual venv/ e instalando requirements.txt"
        python3 -m venv venv
        # shellcheck disable=SC1091
        source venv/bin/activate
        pip install --quiet -r requirements.txt
    fi
    python3 -c "import numpy, pandas, matplotlib, tabulate; \
print('numpy', numpy.__version__, '| pandas', pandas.__version__, \
'| matplotlib', matplotlib.__version__, '| tabulate', tabulate.__version__)" | tee -a "$RES/versiones.txt"
}

# ---- 2. compilar ------------------------------------------------------------
paso_compilar() {
    make -s all
    g++ -O2 -march=native -o pcap2bin pcap2bin.cpp
}

# ---- 3. convertir pcap.gz -> .bin ------------------------------------------
paso_convertir() {
    for d in 25 26 30; do
        local bin="traza$d.bin" gz="$TRAZAS_DIR/${PCAP[$d]}.pcap.gz"
        if [ -s "$bin" ] && [ "$FORZAR_CONVERSION" != 1 ]; then
            echo "$bin ya existe; se reutiliza (FORZAR_CONVERSION=1 para rehacerlo)"
            continue
        fi
        [ -f "$gz" ] || falta "no encuentro $gz. Descarguela de https://mawi.wide.ad.jp/mawi/samplepoint-F/2018/"
        echo "convirtiendo $gz -> $bin"
        zcat "$gz" | ./pcap2bin > "$bin.tmp" 2> "$RES/pcap2bin_$d.log"
        mv "$bin.tmp" "$bin"          # solo queda el .bin si la conversion termino bien
        tail -n 14 "$RES/pcap2bin_$d.log"
    done
}

# ---- 4. pruebas con datos sinteticos (Actividad 1) -------------------------
# Se ejecutan en una carpeta temporal para no ensuciar el repositorio.
paso_pruebas() {
    ./verificar | tee "$RES/verificacion.txt"
    local tmp="$RES/tmp_pruebas"
    rm -rf "$tmp"; mkdir -p "$tmp"
    for f in exacta cambio comparar_dias exacta_dias; do ln -s "$PWD/$f" "$tmp/$f"; done
    cp test_exacta.py test_dias.py "$tmp/"
    ( cd "$tmp"
      python3 test_exacta.py 10 | tail -3
      python3 test_exacta.py 30 | tail -3
      python3 test_dias.py ) 2>&1 | tee "$RES/pruebas_sinteticas.txt"
    rm -rf "$tmp"
}

# ---- 5. verificaciones sobre la traza real (Actividad 1) -------------------
paso_verif_real() {
    # (a) cache vs Actualizar por paquete, T = 10 s, B = 4096 (dos primeros intervalos)
    ./cambio traza26.bin -T 10 -k 512 -s 42 -B 4096 --verif-cache -o /dev/null \
        2> "$RES/verif_cache_real.txt"
    cat "$RES/verif_cache_real.txt"
    # (b) referencia exacta, T = 60 s: debe emitir Q-2 comparaciones
    ./exacta traza26.bin 60 "$RES/exacto_T60.csv" 2> "$RES/exacto_T60.log"
    cat "$RES/exacto_T60.log"
    # (c) sketches guardados vs reconstruccion independiente, sobre una traza recortada
    #     (la reconstruccion es sin cache y seria muy lenta sobre la traza completa)
    head -c $((24 * TEST_SKETCHIO_PKTS)) traza26.bin > "$RES/recorte.bin"
    ./cambio "$RES/recorte.bin" -T 10 -k 512 -s 42 -B 4096 --guardar "$RES/recorte_sk.bin" \
        -o /dev/null 2> /dev/null
    ./test_sketchio "$RES/recorte.bin" "$RES/recorte_sk.bin" | tee "$RES/test_sketchio.txt"
    rm -f "$RES/recorte.bin" "$RES/recorte_sk.bin"
}

# ---- 6. Actividad 2.1 -------------------------------------------------------
paso_21() {
    SEMILLAS="$SEMILLAS_21" NPROC="$NPROC" bash experimentos_21.sh traza26.bin "$RES/act21"
    python3 analizar_21.py "$RES/act21"
}

# ---- 7. Actividad 2.2 -------------------------------------------------------
paso_22() {
    SEMILLAS="$SEMILLAS_22" NPROC="$NPROC" bash experimentos_22.sh \
        traza25.bin traza26.bin traza30.bin "$RES/act22"
    python3 analizar_22.py "$RES/act22"
}

# ---- ejecucion --------------------------------------------------------------
paso "0. versiones de las herramientas"          paso_versiones
paso "1. entorno de Python"                      paso_python
paso "2. compilacion"                            paso_compilar
paso "3. conversion de las trazas (pcap2bin)"    paso_convertir
paso "4. pruebas con datos sinteticos"           paso_pruebas
paso "5. verificaciones sobre la traza real"     paso_verif_real
paso "6. Actividad 2.1"                          paso_21
paso "7. Actividad 2.2"                          paso_22

echo
echo "========================================================================"
echo "Listo. Resultados en $RES/ :"
echo "  verificacion.txt, pruebas_sinteticas.txt, verif_cache_real.txt, test_sketchio.txt"
echo "  act21/  (tablas y figuras de la Actividad 2.1)"
echo "  act22/  (tablas y figuras de la Actividad 2.2)"
echo "  versiones.txt, tiempos.txt  (para reproducibilidad)"
echo "========================================================================"
