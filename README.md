# Proyecto final: Monitor de CPU y memoria en Linux (`monigen`)

- Alumno: David Rivera Morales
- Número de cuenta: `320176876`
- Materia: Sistemas Operativos

## 1. Descripción general

En este proyecto hice `monigen`, un monitor en C (C11) para Linux que muestra en tiempo real el uso del CPU y de la memoria (RAM y swap).

En vez de usar librerías externas o parsear la salida de `top` o `free`, el programa lee directo de `/proc/stat` y `/proc/meminfo` con llamadas al sistema (`open`, `read`, `close`) y saca el resto de los datos del sistema con `sysinfo()`.

Corre en terminal, se va actualizando en tiempo real, acomoda los núcleos según el ancho de la ventana y se puede cerrar al momento con `q` o `Ctrl+C`.

## 2. Estructura del proyecto

Para no tener todo en un solo archivo y poder probar cada parte aparte, separé el código en tres carpetas (`core`, `metrics` y `ui`) con sus headers en `include/` y su implementación en `src/`, y las pruebas aparte en `tests/unit/` y `tests/integration/`:

```text
proyecto-final/
|-- Makefile
|-- README.md
|-- docs/
|   `-- ARQUITECTURA.md
|-- include/
|   |-- core/
|   |   |-- config.h      # configuración y constantes
|   |   |-- cli.h         # argumentos de línea de comandos
|   |   `-- procfs.h      # lectura directa de archivos en /proc
|   |-- metrics/
|   |   |-- cpu.h         # estructuras y funciones de CPU
|   |   `-- mem.h         # estructuras y funciones de RAM y swap
|   `-- ui/
|       |-- format.h      # unidades (KiB/MiB/GiB), barras y colores ANSI
|       |-- input.h       # lectura de 'q' y espera con poll()
|       `-- term.h        # ancho de terminal e impresión en pantalla
|-- src/
|   |-- main.c            # ciclo principal y señales
|   |-- core/
|   |   |-- cli.c
|   |   `-- procfs.c
|   |-- metrics/
|   |   |-- cpu_parse.c
|   |   |-- cpu_compute.c
|   |   `-- mem.c
|   `-- ui/
|       |-- format.c
|       |-- input.c
|       `-- term.c
`-- tests/
    |-- test.h
    |-- runner.c
    |-- unit/
    |   |-- test_procfs.c
    |   |-- test_cpu.c
    |   |-- test_cpu_live.c
    |   `-- test_mem.c
    `-- integration/
        |-- test_cli.c
        `-- test_pty.c
```

Cómo se conectan los módulos, qué syscalls usa cada uno y cómo se calculan los porcentajes está explicado en [docs/ARQUITECTURA.md](docs/ARQUITECTURA.md).

## 3. Requisitos y compilación

Solo hace falta Linux (con `/proc`), `gcc` y `make`.

Para compilar y correrlo:

```bash
make
./bin/monigen
```

En el `Makefile` dejé varios comandos para compilar y probar más rápido:

```bash
make run     # compila y corre en tiempo real (salir con q o Ctrl+C)
make once    # imprime una sola muestra en texto plano y termina
make test    # compila y corre las pruebas
make debug   # compila y corre todo con AddressSanitizer y UBSan
make clean   # borra build/ y bin/
```

## 4. Opciones de ejecución

```text
./bin/monigen [opciones]
  -i <ms>   Intervalo de actualización en milisegundos (100-60000, por defecto 1000)
  -n <num>  Número de muestras antes de terminar (0 = infinito)
  -1        Captura una sola muestra (250 ms de delta de CPU) y termina
  -p        Modo texto plano (sin limpiar pantalla ni colores ANSI)
  -h        Muestra esta ayuda
```

Ejemplos:

```bash
./bin/monigen -i 500
./bin/monigen -i 1000 -n 3 -p
```

Cuando se corre en terminal se puede salir en cualquier momento con `q` (o `Q`) o con `Ctrl+C`, y al cerrar vuelve a dejar el cursor y la terminal como estaban.

## 5. Ejemplo de salida y pruebas

Salida de `./bin/monigen -1 -p`:

```text
================================================================================
monigen v0.1.0  |  Monitor de CPU y Memoria en Linux
Hora: 2026-12-23 03:57:26  |  Uptime: 1d 19:01:00  |  Procesos: 876  |  Load: 0.04 0.04 0.00
================================================================================
[PROCESADOR (CPU) - /proc/stat]  (12 núcleos lógicos)
  Total : [----------------------------]   0.8%   (usr  0.4% | sys  0.4% | iowait  0.0% | idle 99.2%)
  Núcleos:
    cpu0  [------------]   0.0%   cpu1  [#-----------]   5.0%
    cpu2  [#-----------]   4.8%   cpu3  [------------]   0.0%
    cpu4  [------------]   0.0%   cpu5  [------------]   0.0%
    cpu6  [------------]   0.0%   cpu7  [------------]   0.0%
    cpu8  [------------]   0.0%   cpu9  [------------]   0.0%
    cpu10 [------------]   0.0%   cpu11 [#-----------]   4.8%

[MEMORIA (RAM / SWAP) - /proc/meminfo + sysinfo()]
  RAM   : [##--------------------------]   6.0%   (3.69 GiB / 61.95 GiB)
  Detalle: Disp: 58.27 GiB | Libre: 7.32 GiB | Buffers: 10.22 GiB | Caché+Recl: 41.44 GiB
  Swap  : [----------------------------]   0.0%   (512 KiB / 8.00 GiB)
================================================================================
Muestra #1  |  Intervalo real: 0.20s  |  Configurado: 200 ms  |  q o Ctrl+C para salir
```

Para probar la lectura de `/proc`, los porcentajes de CPU y las cuentas de memoria corrí:

```bash
make test
make debug
```

Salida de `make test`:

```text
Pruebas unitarias y de módulo (tests/unit/):
  [OK]    unit/procfs
  [OK]    unit/cpu
  [OK]    unit/mem
Pruebas de integración (tests/integration/):
  [OK]    integration/cli
  [OK]    integration/pty
OK: todas las pruebas pasaron (5/5).
```

Las pruebas cubren dos niveles:
- **Unitarias y de módulo**: revisan cada módulo por separado con casos de prueba fijos (líneas incompletas, campos desordenados, valores mayores al total, contadores sin cambio) y contra `/proc/stat`, `/proc/meminfo`, `sysinfo()` y `sysconf()`.
- **Integración**: ejecutan directamente el binario `./bin/monigen` como proceso real con `fork`/`execv`, validando banderas (`-h`, `-1`, `-n`, `-p`, argumentos inválidos), salida completa sin códigos ANSI en pipe, y salida limpia con `q`, `Q`, `Ctrl+C` y `SIGTERM` en una pseudo-terminal real verificando que se restaure `termios`.

Con `make debug` se compila y corre todo (incluyendo el binario `monigen-asan` dentro de las pruebas de integración) con AddressSanitizer y UBSan para revisar que no haya fugas ni errores de memoria.
