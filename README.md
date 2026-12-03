# Tarea 2 2026 – Sketch de Cauchy para estimar cuánto cambia el tráfico de una red

Tópicos en Grandes Volúmenes de Datos.

- **Integrantes:** _(completar: nombre 1, nombre 2, nombre 3)_
- **Repositorio:** _(completar URL)_

Implementación en C++17 del sketch de Cauchy (Indyk, 2000) con un caché de tamaño fijo, una referencia exacta con tablas hash, y los experimentos de las Actividades 1, 2.1 y 2.2 sobre trazas MAWI (samplepoint-F, 2018, 14:00 h). La clave en toda la tarea es la **IP de destino**.

## 1. Dependencias

| Herramienta | Para qué | Versión usada |
|---|---|---|
| `g++` con soporte C++17 | compilar | _(completar: `g++ --version`)_ |
| `make` | compilar | _(completar: `make --version`)_ |
| `zcat` (gzip) | descomprimir las trazas | _(completar)_ |
| `python3` | pruebas y análisis | _(completar: `python3 --version`)_ |
| `numpy`, `pandas`, `matplotlib`, `tabulate` | tablas y figuras | _(completar: `pip freeze > requirements.txt`)_ |

Instalación de las librerías de Python (recomendado, en un entorno virtual):

```bash
python3 -m venv venv
source venv/bin/activate
pip install numpy pandas matplotlib tabulate
```

Sistema operativo en que se desarrolló: Linux / WSL (Ubuntu). Se asume una máquina **little-endian** (x86-64 o ARM64), igual que `pcap2bin`.

## 2. Datos

Las trazas **no** se incluyen en el repositorio (cada una ocupa unos 2,5 GB ya convertida). Se descargan de
<https://mawi.wide.ad.jp/mawi/samplepoint-F/2018/>:

| Archivo | Día (2018) | Uso |
|---|---|---|
| `201801251400.pcap.gz` | jueves 25 de enero | Actividad 2.2 |
| `201801261400.pcap.gz` | viernes 26 de enero | Actividades 2.1 y 2.2 |
| `201801301400.pcap.gz` | martes 30 de enero | Actividad 2.2 (contraste) |

Ubicación esperada: los `.pcap.gz` en la raíz del repositorio (o donde prefiera, ajustando las rutas de los comandos). Los `.bin` convertidos también se dejan en la raíz, con los nombres `traza25.bin`, `traza26.bin` y `traza30.bin`.

### Conversión pcap → binario

`pcap2bin.cpp` es material de apoyo de la Tarea 1. Emite un registro de 24 bytes por paquete (timestamp en µs, IPs, puertos, largo, protocolo, banderas). Descarta los paquetes IPv6 por defecto.

```bash
g++ -O2 -march=native -o pcap2bin pcap2bin.cpp
zcat 201801251400.pcap.gz | ./pcap2bin > traza25.bin
zcat 201801261400.pcap.gz | ./pcap2bin > traza26.bin
zcat 201801301400.pcap.gz | ./pcap2bin > traza30.bin
```

El formato del registro está documentado en `trace.hpp` y en la cabecera de `pcap2bin.cpp`.

## 3. Compilar

```bash
make            # compila verificar, exacta, cambio, test_sketchio, comparar_dias, exacta_dias
make clean      # borra ejecutables y archivos temporales de las pruebas
```

## 4. Qué hace cada archivo

### Núcleo (bibliotecas, solo cabeceras)

| Archivo | Contenido |
|---|---|
| `cauchy.hpp` | Sketch de Cauchy (Algoritmo 1): `Mezclar` (splitmix64), `Entrada`, `Inicializar`, `Actualizar`, `EstimarDistancia`, `Sumar`; y el **caché de tamaño fijo** (`InicializarCache`, `Registrar`, `Vaciar`, `Phi`). |
| `sketchio.hpp` | Guardar y cargar el sketch de cada intervalo (formato binario documentado en la cabecera del archivo); `sketch_total` suma todos los sketches de una traza. |
| `trace.hpp` | Lector de las trazas binarias de `pcap2bin` (registro de 24 bytes). |

### Programas

| Programa | Qué hace |
|---|---|
| `verificar` | Verificaciones de la Actividad 1: valores de referencia del enunciado, `mediana(\|C_ji\|) ≈ 1` sobre 2·10⁶ entradas, determinismo de `(σ, j, i)`, una IP con cuenta `c` contra un sketch vacío (`L̂ ≈ c`) con 200 semillas por celda, y caché contra `Actualizar` por paquete. **No necesita trazas.** |
| `exacta` | Referencia exacta (tabla hash IP → cuenta por intervalo): `N_q`, `L_q` y `r_q` entre intervalos consecutivos. |
| `cambio` | Algoritmo 2: sketch + caché sobre intervalos consecutivos. Ver opciones abajo. |
| `test_sketchio` | Comprueba que los sketches guardados por `cambio --guardar` coinciden con una reconstrucción independiente (sin caché). |
| `comparar_dias` | Actividad 2.2, lado sketch: `L̂` por intervalo y de las trazas completas entre dos archivos de sketches. |
| `exacta_dias` | Actividad 2.2, referencia exacta entre dos trazas, ranking de las IPs que más aportan a `L` y su caracterización (protocolo, puertos, banderas, fuentes). |

### Scripts

| Script | Qué hace |
|---|---|
| `experimentos_21.sh` | Todos los experimentos de la Actividad 2.1 (60 corridas de error, referencia exacta y medición del caché). |
| `analizar_21.py` | Tablas y figuras de la Actividad 2.1. |
| `reproducir.sh` | Ejecuta todo el procedimiento (conversión, pruebas, verificaciones, 2.1 y 2.2) sin intervención manual. |
| `experimentos_22.sh` | Todos los experimentos de la Actividad 2.2. |
| `analizar_22.py` | Tablas y figuras de la Actividad 2.2. |
| `test_exacta.py` | Prueba de `exacta` contra un cálculo independiente en Python (traza sintética). |
| `test_dias.py` | Prueba de `exacta_dias`, `cambio --guardar` y `comparar_dias` (trazas sintéticas). |

### Opciones de `cambio`

```
./cambio <traza.bin> [-T seg] [-k n] [-s sigma] [-B n] [--exacto] [--hasta-q Q]
                     [--verif-cache] [--guardar archivo] [-o salida.csv]
```

| Opción | Significado | Por defecto |
|---|---|---|
| `-T` | largo del intervalo en segundos | 60 |
| `-k` | filas del sketch | 512 |
| `-s` | semilla σ de 64 bits | 42 |
| `-B` | ranuras del caché; `-B 0` = sin caché | 4096 |
| `--exacto` | calcula también `L_q` exacto y el error relativo | – |
| `--hasta-q Q` | termina al cerrar el intervalo `Q` (para medir el caso sin caché) | – |
| `--verif-cache` | compara caché contra `Actualizar` por paquete en los dos primeros intervalos | – |
| `--guardar` | guarda el sketch de cada intervalo (para la 2.2) | – |
| `-o` | CSV de salida (`q,Nq,Nq_ant,Lhat,rhat[,L,r,err_rel]`) | stdout |

Al terminar, `cambio` imprime en stderr la duración `D`, el número de intervalos `Q`, el chequeo de que las comparaciones emitidas son `Q−2`, `φ_B`, el throughput y la memoria.

## 5. Diseño del caché

Caché directo (*direct-mapped*) de `B` ranuras `(ip, cuenta)`; ocupa `16·B` bytes, independiente del tráfico.

- `Registrar(S, K, i)`: calcula la ranura `Mezclar(i ⊕ sal) mod B`. Si está vacía, guarda `(i, 1)`. Si ya tiene la misma IP, suma 1 a la cuenta. Si tiene otra IP (choque), descarga la vieja con `Actualizar(S, ip_vieja, cuenta_vieja)` y guarda `(i, 1)`. Costo O(1).
- `Vaciar(S, K)`: descarga todas las ranuras ocupadas con `Actualizar` y deja el caché vacío. Costo O(B) más sus llamadas.
- **Invariante:** sea `x` el vector de cuentas de los paquetes registrados desde el último reinicio. Entonces
  `y = C·x − Σ_{ranuras ocupadas} cuenta · C_{·,ip}`.
  Es decir, lo registrado está en el sketch o en el caché, nunca en ambos ni en ninguno. Tras `Vaciar` el caché queda vacío y `y = C·x`, que es lo que daría `Actualizar(S, i, 1)` por cada paquete (salvo redondeo).

## 6. Cómo reproducir

Orden recomendado, desde la raíz del repositorio y con las trazas convertidas (sección 2).

### 6.1 Pruebas rápidas (sin trazas, de segundos a minutos)

```bash
make test
mkdir -p resultados && ./verificar | tee resultados/verificacion.txt
```

`make test` corre `verificar`, `test_exacta.py` y `test_dias.py`. Debe terminar con `TODO OK` / `RESULTADO: OK`.

### 6.2 Verificación del caché sobre la traza real (Actividad 1)

```bash
./cambio traza26.bin -T 10 -k 512 -s 42 -B 4096 --verif-cache -o /dev/null
./exacta traza26.bin 60 resultados/exacto_T60.csv
```

La primera línea reporta la diferencia relativa entre el `L̂` con caché y el `L̂` por paquete en dos intervalos de 10 s. La segunda comprueba que se emiten `Q−2` comparaciones.

### 6.3 Actividad 2.1 (intervalos consecutivos, día 26)

```bash
chmod +x experimentos_21.sh       # si hace falta
./experimentos_21.sh traza26.bin resultados/act21
python3 analizar_21.py resultados/act21
```

Variables opcionales de `experimentos_21.sh`: `TS`, `KS`, `SEMILLAS`, `NPROC`, `B_ERR`.

### 6.4 Actividad 2.2 (comparación entre días)

```bash
chmod +x experimentos_22.sh       # si hace falta
./experimentos_22.sh traza25.bin traza26.bin traza30.bin resultados/act22
python3 analizar_22.py resultados/act22
```

Variables opcionales de `experimentos_22.sh`: `T`, `K`, `B`, `SEMILLAS`, `NPROC`.

### 6.5 Todo de una vez: `reproducir.sh`

En un repositorio recién clonado y con los tres `.pcap.gz` en la raíz (o en la carpeta indicada por `TRAZAS_DIR`), un solo comando ejecuta los pasos 2 a 6.4, sin intervención manual:

```bash
./reproducir.sh                    # o: bash reproducir.sh
TRAZAS_DIR=/ruta/a/trazas ./reproducir.sh
```

Pasos que realiza, en orden: versiones de las herramientas, entorno de Python (crea `venv/` desde `requirements.txt` si faltan las librerías), compilación, conversión de las trazas con `pcap2bin` (se reutilizan los `.bin` ya existentes; `FORZAR_CONVERSION=1` los rehace), pruebas con datos sintéticos, verificaciones sobre la traza real (caché con `T = 10` s, referencia exacta y guardado de sketches sobre una traza recortada), Actividad 2.1 y Actividad 2.2. Escribe además `resultados/versiones.txt` y `resultados/tiempos.txt` con el tiempo de cada paso.

Variables opcionales: `TRAZAS_DIR`, `FORZAR_CONVERSION`, `SEMILLAS_21`, `SEMILLAS_22`, `NPROC`, `TEST_SKETCHIO_PKTS`.

## 7. Resultados: dónde quedan

| Ruta | Contenido |
|---|---|
| `resultados/verificacion.txt` | salida de `./verificar` |
| `resultados/verif_cache_real.txt`, `test_sketchio.txt`, `pruebas_sinteticas.txt` | verificación del caché con la traza real, de los sketches guardados y de las pruebas sintéticas |
| `resultados/versiones.txt`, `tiempos.txt` | versiones de las herramientas y tiempo de cada paso de `reproducir.sh` |
| `resultados/act21/exacto_T*.csv` y `.log` | referencia exacta por T, con `D`, `Q` y memoria de la tabla |
| `resultados/act21/sk_T*_k*_s*.csv` y `.log` | sketch por T, k y semilla |
| `resultados/act21/cache_B*.log` | `φ_B` y throughput por tamaño de caché |
| `resultados/act21/tabla_error.md`, `tabla_cache.md`, `fig_error_vs_k.png`, `fig_r.png` | tablas y figuras de la 2.1 |
| `resultados/act22/*.md`, `fig_22_L.png`, `fig_22_r.png` | tablas y figuras de la 2.2 |
| `resultados/act22/exacto_*_top.csv`, `exacto_*_carac.csv` | IPs que más aportan a `L` y su caracterización |

Los sketches guardados (`resultados/act22/sk*_s*.bin`) son pequeños (unos 60 KiB por traza con `k = 512` y `T = 60`).

## 8. Semillas utilizadas

| Experimento | Semillas σ |
|---|---|
| `verificar` | 42 (valores de referencia); 1000 a 1199 (prueba de una sola IP) |
| Actividad 2.1 | 1, 2, 3, 4, 5 |
| Actividad 2.2 | 42 y 43 (misma semilla en ambos días; en "semillas distintas": día 25 con 42, día 26 con 43) |

## 9. Tiempos aproximados

Medidos en el computador del grupo (WSL, traza del día 26, 102 202 137 paquetes IPv4, `k = 512`, `B = 4096`):

| Ejecución | Tiempo |
|---|---|
| `cambio` con `--exacto`, `T = 60` s | 383 s |
| `cambio --verif-cache`, `T = 10` s (dos intervalos) | 43 s |

El tiempo de cada paso del procedimiento completo queda registrado en `resultados/tiempos.txt` al ejecutar `reproducir.sh` (_completar aquí un resumen con esos valores_). El caso sin caché (`-B 0`) es lento: por eso solo se mide sobre un tramo con `--hasta-q`.

## 10. Notas

- **No subir las trazas ni los `.bin`** al repositorio. Se sugiere un `.gitignore` con `*.bin`, `*.pcap*`, `venv/` y los ejecutables.
- Si `./script.sh` da `Permission denied`: `chmod +x script.sh`. Si da `bad interpreter` por saltos de línea de Windows: `sed -i 's/\r$//' script.sh`.
- `pcap2bin` descarta IPv6, por lo que los paquetes procesados son algo menos que los del enunciado (en el día 26: 102 202 137 de 106 455 519 frames).
- Los sketches solo son comparables si tienen el mismo `k`, el mismo `T` y la misma semilla σ. `comparar_dias` lo exige.
