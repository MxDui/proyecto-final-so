# Arquitectura de `monigen`

- Alumno: David Rivera Morales
- Número de cuenta: `320176876`
- Materia: Sistemas Operativos

## 1. Cómo está dividido

Separé el programa en tres partes para que la lectura del sistema, los cálculos y la interfaz en terminal no queden revueltos:

- `core/`: lectura directa de archivos en `/proc` y manejo de opciones de línea de comandos.
- `metrics/`: lectura de `/proc/stat` y `/proc/meminfo`, cálculo de porcentajes y consulta a `sysinfo()`.
- `ui/`: formato de texto y barras, lectura de la tecla `q` e impresión en terminal.
- `src/main.c`: ciclo de muestreo y manejo de señales.

```mermaid
flowchart LR
  Kernel[Kernel Linux<br/>/proc y syscalls]
  Procfs[core/procfs<br/>open, read, close]
  CLI[core/cli<br/>getopt]
  CPU[metrics/cpu<br/>/proc/stat]
  Mem[metrics/mem<br/>/proc/meminfo + sysinfo]
  Main[src/main.c<br/>ciclo y señales]
  Input[ui/input<br/>termios + poll]
  Format[ui/format<br/>unidades y barras]
  Term[ui/term<br/>ioctl + salida]

  Kernel --- Procfs
  Kernel --- Mem
  Procfs --- CPU
  Procfs --- Mem
  CLI --- Main
  CPU --- Main
  Mem --- Main
  Input --- Main
  Main --- Term
  Format --- Term
```

Dejarlo así ayuda bastante para las pruebas: `cpu_parse()` y `mem_parse()` solo reciben texto, así que puedo probarlos con casos de prueba fijos en `tests/`, y aparte probar `cpu_read()` y `mem_read()` directo contra el sistema.

## 2. Módulos y archivos

| Módulo | Archivos | Qué hace |
|:--|:--|:--|
| `core/procfs` | `include/core/procfs.h`, `src/core/procfs.c` | Lee archivos completos con `open`, `read` y `close`. Va duplicando la memoria reservada conforme lee porque en `/proc` el tamaño suele reportarse como 0. |
| `core/cli` | `include/core/cli.h`, `src/core/cli.c` | Lee las banderas `-i`, `-n`, `-1`, `-p` y `-h` con `getopt()` y revisa que los valores estén en rango. |
| `metrics/cpu` | `include/metrics/cpu.h`, `src/metrics/cpu_parse.c`, `src/metrics/cpu_compute.c` | Saca los contadores de `/proc/stat` (global y por núcleo) y calcula los porcentajes comparando dos lecturas seguidas. |
| `metrics/mem` | `include/metrics/mem.h`, `src/metrics/mem.c` | Junta los datos de `sysinfo()` (uptime, procesos y load average) con `/proc/meminfo` para sacar RAM y swap. |
| `ui/format` | `include/ui/format.h`, `src/ui/format.c` | Convierte KiB a MiB/GiB, formatea uptime y hora, dibuja las barras `[####----]` y checa si `stdout` es terminal. |
| `ui/input` | `include/ui/input.h`, `src/ui/input.c` | Quita el eco y la espera de Enter en `stdin` con `termios` para leer `q` al instante y espera entre muestras con `poll()`. |
| `ui/term` | `include/ui/term.h`, `src/ui/term.c` | Saca el ancho de la terminal con `ioctl(TIOCGWINSZ)`, oculta/restaura el cursor e imprime cada sección. |
| `main` | `src/main.c` | Instala los manejadores de `SIGINT`, `SIGTERM` y `SIGWINCH`, mide el tiempo real entre muestras y corre el ciclo principal. |

## 3. Llamadas al sistema usadas

| Syscall / función | Dónde se usa | Para qué sirve |
|:--|:--|:--|
| `open()`, `read()`, `close()` | `src/core/procfs.c` | Leer `/proc/stat` y `/proc/meminfo` directo, manejando lecturas parciales y `EINTR`. |
| `sysinfo()` | `src/metrics/mem.c` | Sacar en una sola llamada el uptime, número de procesos, load average y memoria base. |
| `clock_gettime(CLOCK_MONOTONIC)` | `src/main.c`, `src/ui/input.c` | Medir el tiempo real entre muestras y la espera sin depender de cambios en la hora del reloj. |
| `sigaction()` | `src/main.c` | Manejar `SIGINT`, `SIGTERM` y `SIGWINCH` para salir limpio y detectar cuando cambia el tamaño de la ventana. |
| `poll()` | `src/ui/input.c` | Esperar el intervalo configurado despertando al instante si se presiona `q` o llega una señal. |
| `tcgetattr()`, `tcsetattr()` | `src/ui/input.c` | Dejar `stdin` sin eco ni espera de Enter para leer `q` de inmediato, y restaurarlo al salir. |
| `ioctl(STDOUT_FILENO, TIOCGWINSZ)` | `src/ui/term.c` | Consultar cuántas columnas tiene la terminal para acomodar los núcleos en 1, 2 o 3 columnas. |
| `isatty()` | `src/ui/format.c`, `src/ui/input.c` | Ver si `stdin`/`stdout` son una terminal real o una redirección/pipe para no mandar colores ANSI ni tocar `termios` si no hace falta. |

## 4. Cómo se calculan las métricas

### 4.1 Uso de CPU (`/proc/stat`)

En `/proc/stat`, el kernel lleva contadores acumulados desde que prendió la máquina (`user`, `nice`, `system`, `idle`, `iowait`, `irq`, `softirq` y `steal`). Como son acumulados, con una sola lectura no alcanza para saber el uso actual, así que tomo una captura anterior `prev` y una actual `cur` y calculo las diferencias:

```text
inactivo = d_idle + d_iowait
activo   = d_user + d_nice + d_system + d_irq + d_softirq + d_steal
total    = activo + inactivo

CPU %    = (activo / total) * 100
```

La misma cuenta aplica para el total `cpu` y para cada núcleo (`cpu0`, `cpu1`, ...). Si `total == 0` se reporta `0.0%` activo y `100.0%` inactivo para no dividir entre cero. También uso `safe_delta` para que la resta no se vaya a números gigantes si algún contador no avanzó.

### 4.2 Uso de memoria (`/proc/meminfo` y `sysinfo()`)

En Linux el kernel usa buena parte de la RAM libre como caché y buffers, pero esa memoria se libera cuando algún proceso la necesita. Si se usara solo `MemFree`, casi siempre parecería que ya casi no hay RAM.

Por eso se usa `MemAvailable` (como `free` y `htop`), y si llegara a faltar se estima sumando `MemFree + Buffers + Cached + SReclaimable`:

```text
RAM usada  = MemTotal - MemAvailable
RAM %      = (RAM usada / MemTotal) * 100

Swap usada = SwapTotal - SwapFree
Swap %     = (Swap usada / SwapTotal) * 100
```

Si algún valor llega a pasar del total se limita al total para no tener restas negativas.

## 5. Pruebas

Las pruebas están en `tests/` divididas en unitarias/de módulo e integración, y se corren con `make test`:

- **Unitarias y de módulo (`tests/unit/`):**
  - `tests/unit/test_procfs.c`: revisa errores (`EINVAL`, `ENOENT`), archivos vacíos y alrededor de 4096 bytes para forzar `realloc()`, y que `/proc/stat` y `/proc/meminfo` reales se lean completos.
  - `tests/unit/test_cpu.c` y `tests/unit/test_cpu_live.c`: revisa que los porcentajes sumen 100%, que no se crucen saltos de línea si faltan columnas, contadores sin cambio o menores al anterior, 16 núcleos simulados y una prueba en vivo metiendo carga de CPU por 150 ms.
  - `tests/unit/test_mem.c`: revisa campos desordenados, cálculo cuando falta `MemAvailable`, valores mayores al total y comparación contra los datos reales de `sysinfo()` y `sysconf()`.
- **Integración (`tests/integration/`, ejecutando el binario `monigen` completo):**
  - `tests/integration/test_cli.c`: lanza el ejecutable con `fork()`, `execv()` y `pipe()` para probar `-h`, argumentos inválidos, `-1 -p` y `-i 150 -n 2 -p`, revisando las secciones de salida y que no se filtren códigos ANSI.
  - `tests/integration/test_pty.c`: abre un PTY POSIX (`posix_openpt`, `grantpt`, `unlockpt`, `ptsname`), corre `monigen` conectado a esa terminal y comprueba que salga con código `0` y restaure `termios` al mandar `q`, `Q`, `Ctrl+C` o `SIGTERM`.

Además, `make debug` compila las pruebas y `monigen-asan` con `-fsanitize=address,undefined` y corre todas las pruebas (incluyendo las de integración contra `monigen-asan`) para asegurar que no haya fugas ni errores de memoria.
