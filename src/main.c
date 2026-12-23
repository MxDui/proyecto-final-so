#define _POSIX_C_SOURCE 200809L

#include "core/cli.h"
#include "core/config.h"
#include "metrics/cpu.h"
#include "metrics/mem.h"
#include "ui/input.h"
#include "ui/term.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static volatile sig_atomic_t g_stop = 0;
static volatile sig_atomic_t g_resized = 0;

/*
 * @brief  Señal de salida (SIGINT/SIGTERM): marca g_stop para terminar el ciclo.
 * @param  signo  número de señal recibida (no se usa).
 * @return No retorna valor.
 */
static void handle_exit_signal(int signo) {
    (void)signo;
    g_stop = 1;
}

/*
 * @brief  Señal de cambio de tamaño de la ventana de la terminal.
 * @param  signo  número de señal recibida (no se usa).
 * @return No retorna valor.
 */
static void handle_winch_signal(int signo) {
    (void)signo;
    g_resized = 1;
}

/*
 * @brief  Instala los manejadores para SIGINT, SIGTERM y SIGWINCH.
 * @return 0 si todo bien, -1 si falla el registro de SIGINT o SIGTERM.
 */
static int install_signal_handlers(void) {
    struct sigaction sa_exit;
    sa_exit.sa_handler = handle_exit_signal;
    sigemptyset(&sa_exit.sa_mask);
    sa_exit.sa_flags = 0;

    if (sigaction(SIGINT, &sa_exit, NULL) != 0 || sigaction(SIGTERM, &sa_exit, NULL) != 0) {
        return -1;
    }

    struct sigaction sa_winch;
    sa_winch.sa_handler = handle_winch_signal;
    sigemptyset(&sa_winch.sa_mask);
    sa_winch.sa_flags = 0;
    (void)sigaction(SIGWINCH, &sa_winch, NULL);

    return 0;
}

/*
 * @brief  Diferencia en segundos entre dos lecturas de CLOCK_MONOTONIC.
 * @param  start  instante inicial.
 * @param  end    instante final.
 * @return Segundos transcurridos.
 */
static double elapsed_seconds(const struct timespec *start, const struct timespec *end) {
    double sec = (double)(end->tv_sec - start->tv_sec);
    double nsec = (double)(end->tv_nsec - start->tv_nsec) / 1e9;
    return sec + nsec;
}

/*
 * @brief  Toma una muestra de CPU y memoria, la imprime en pantalla y
 *         actualiza la captura previa.
 * @param  cfg       configuración activa del monitor.
 * @param  prev_cpu  captura anterior de CPU (se reemplaza por la nueva).
 * @param  t_prev    marca de tiempo anterior (se actualiza a la actual).
 * @param  sample    contador consecutivo de muestras.
 * @return 0 si la muestra salió bien, -1 si hubo un error de lectura o cálculo.
 */
static int run_sample_step(const Config *cfg,
                           CpuSnapshot *prev_cpu,
                           struct timespec *t_prev,
                           size_t *sample) {
    struct timespec t_now;
    clock_gettime(CLOCK_MONOTONIC, &t_now);
    double dt = elapsed_seconds(t_prev, &t_now);
    *t_prev = t_now;

    CpuSnapshot cur_cpu;
    if (cpu_read(&cur_cpu) != 0) {
        perror("Error leyendo /proc/stat");
        return -1;
    }

    CpuUsage usage;
    if (cpu_compute(prev_cpu, &cur_cpu, &usage) != 0) {
        cpu_snapshot_free(&cur_cpu);
        fprintf(stderr, "Error calculando uso de CPU\n");
        return -1;
    }

    MemInfo mem;
    if (mem_read(&mem) != 0) {
        cpu_usage_free(&usage);
        cpu_snapshot_free(&cur_cpu);
        perror("Error leyendo métricas de memoria");
        return -1;
    }

    (*sample)++;
    term_render(cfg, &usage, &mem, *sample, dt);

    cpu_usage_free(&usage);
    cpu_snapshot_free(prev_cpu);
    *prev_cpu = cur_cpu;
    return 0;
}

/*
 * @brief  Punto de entrada: toma muestras periódicas de CPU y memoria hasta
 *         recibir Ctrl+C o completar el número de muestras pedido.
 * @param  argc  cantidad de argumentos.
 * @param  argv  arreglo de argumentos.
 * @return EXIT_SUCCESS al terminar bien, EXIT_FAILURE si falla el inicio.
 */
int main(int argc, char **argv) {
    Config cfg;
    int parse_rc = cli_parse_args(argc, argv, &cfg);
    if (parse_rc != 0) {
        return (parse_rc > 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (install_signal_handlers() != 0) {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    CpuSnapshot prev_cpu;
    if (cpu_read(&prev_cpu) != 0) {
        perror("No se pudo leer /proc/stat");
        return EXIT_FAILURE;
    }

    struct timespec t_prev;
    clock_gettime(CLOCK_MONOTONIC, &t_prev);
    input_init();
    term_init(cfg.plain_mode);

    size_t sample = 0;
    while (!g_stop) {
        if (input_wait_ms(cfg.interval_ms, &g_stop) != 0) {
            break;
        }
        if (g_resized) {
            g_resized = 0;
        }
        if (run_sample_step(&cfg, &prev_cpu, &t_prev, &sample) != 0) {
            break;
        }
        if (cfg.max_samples > 0 && (int)sample >= cfg.max_samples) {
            break;
        }
    }

    cpu_snapshot_free(&prev_cpu);
    term_cleanup(cfg.plain_mode);
    input_cleanup();
    return EXIT_SUCCESS;
}
