#define _POSIX_C_SOURCE 200809L

#include "ui/term.h"
#include "ui/format.h"

#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

/*
 * @brief  Imprime el encabezado con versión, hora, tiempo encendido y carga.
 * @param  mem    métricas actuales del sistema.
 * @param  width  ancho de la terminal en columnas.
 * @param  tty    true si se usan colores ANSI.
 * @return No retorna valor.
 */
static void render_header(const MemInfo *mem, int width, bool tty) {
    char time_buf[32];
    char up_buf[32];
    ui_format_now(time_buf, sizeof(time_buf));
    ui_format_uptime(mem->uptime_sec, up_buf, sizeof(up_buf));

    ui_print_rule(width);
    printf("%s%smonigen v%s%s  |  Monitor de CPU y Memoria en Linux\n",
           tty ? ANSI_BOLD : "", tty ? ANSI_CYAN : "", MONIGEN_VERSION, tty ? ANSI_RESET : "");
    printf("Hora: %s  |  Uptime: %s  |  Procesos: %u  |  Load: %.2f %.2f %.2f\n",
           time_buf, up_buf, (unsigned)mem->total_procs,
           mem->load_avg[0], mem->load_avg[1], mem->load_avg[2]);
    ui_print_rule(width);
}

/*
 * @brief  Imprime la sección de CPU (total, desglose y cuadrícula por núcleo).
 * @param  cpu    porcentajes de CPU calculados.
 * @param  width  ancho de la terminal para repartir columnas.
 * @param  tty    true si se usan colores ANSI.
 * @return No retorna valor.
 */
static void render_cpu_section(const CpuUsage *cpu, int width, bool tty) {
    printf("%s[PROCESADOR (CPU) - /proc/stat]%s  (%zu núcleos lógicos)\n",
           tty ? ANSI_BOLD : "", tty ? ANSI_RESET : "", cpu->core_count);
    printf("  Total : ");
    ui_print_bar(cpu->total_pct, 28, tty);
    printf(" %5.1f%%   (usr %4.1f%% | sys %4.1f%% | iowait %4.1f%% | idle %4.1f%%)\n",
           cpu->total_pct, cpu->user_pct, cpu->system_pct, cpu->iowait_pct, cpu->idle_pct);

    if (cpu->core_count == 0 || !cpu->core_pcts) {
        return;
    }

    int cols = (width >= 96) ? 3 : ((width >= 64) ? 2 : 1);
    printf("  Núcleos:\n");
    for (size_t i = 0; i < cpu->core_count; i++) {
        if ((int)(i % (size_t)cols) == 0) {
            fputs("    ", stdout);
        }
        printf("cpu%-2zu ", i);
        ui_print_bar(cpu->core_pcts[i], 12, tty);
        printf(" %5.1f%%", cpu->core_pcts[i]);

        if ((int)(i % (size_t)cols) == cols - 1 || i + 1 == cpu->core_count) {
            putchar('\n');
        } else {
            fputs("   ", stdout);
        }
    }
}

/*
 * @brief  Imprime la sección de memoria RAM y swap con su desglose.
 * @param  mem  métricas actuales de memoria.
 * @param  tty  true si se usan colores ANSI.
 * @return No retorna valor.
 */
static void render_mem_section(const MemInfo *mem, bool tty) {
    char used_s[24], total_s[24], avail_s[24], free_s[24], buf_s[24], cache_s[24];
    char sw_used_s[24], sw_total_s[24];
    ui_format_kib(mem->used_kb, used_s, sizeof(used_s));
    ui_format_kib(mem->total_kb, total_s, sizeof(total_s));
    ui_format_kib(mem->available_kb, avail_s, sizeof(avail_s));
    ui_format_kib(mem->free_kb, free_s, sizeof(free_s));
    ui_format_kib(mem->buffers_kb, buf_s, sizeof(buf_s));
    ui_format_kib(mem->cached_kb + mem->sreclaimable_kb, cache_s, sizeof(cache_s));
    ui_format_kib(mem->swap_used_kb, sw_used_s, sizeof(sw_used_s));
    ui_format_kib(mem->swap_total_kb, sw_total_s, sizeof(sw_total_s));

    printf("%s[MEMORIA (RAM / SWAP) - /proc/meminfo + sysinfo()]%s\n",
           tty ? ANSI_BOLD : "", tty ? ANSI_RESET : "");
    printf("  RAM   : ");
    ui_print_bar(mem->used_pct, 28, tty);
    printf(" %5.1f%%   (%s / %s)\n", mem->used_pct, used_s, total_s);
    printf("  Detalle: Disp: %s | Libre: %s | Buffers: %s | Caché+Recl: %s\n",
           avail_s, free_s, buf_s, cache_s);

    printf("  Swap  : ");
    ui_print_bar(mem->swap_used_pct, 28, tty);
    printf(" %5.1f%%   (%s / %s)\n", mem->swap_used_pct, sw_used_s, sw_total_s);
}

/*
 * @brief  Imprime el pie con el número de muestra e intervalo actual.
 * @param  cfg           configuración activa.
 * @param  sample_index  número de muestra actual.
 * @param  elapsed_sec   segundos reales desde la muestra anterior.
 * @param  width         ancho de la terminal en columnas.
 * @return No retorna valor.
 */
static void render_footer(const Config *cfg,
                          size_t sample_index,
                          double elapsed_sec,
                          int width) {
    ui_print_rule(width);
    printf("Muestra #%zu  |  Intervalo real: %.2fs  |  Configurado: %d ms  |  q o Ctrl+C para salir\n",
           sample_index, elapsed_sec, cfg->interval_ms);
}

/*
 * @brief  Oculta el cursor al iniciar si stdout es una terminal interactiva.
 * @param  plain_mode  true para desactivar códigos ANSI.
 * @return No retorna valor.
 */
void term_init(bool plain_mode) {
    if (ui_is_tty(plain_mode)) {
        fputs(ANSI_HIDE_CURSOR, stdout);
        fflush(stdout);
    }
}

/*
 * @brief  Restaura colores y vuelve a mostrar el cursor al salir.
 * @param  plain_mode  true si el monitor corrió en modo plano.
 * @return No retorna valor.
 */
void term_cleanup(bool plain_mode) {
    if (ui_is_tty(plain_mode)) {
        fputs(ANSI_RESET ANSI_SHOW_CURSOR "\n", stdout);
        fflush(stdout);
    }
}

/*
 * @brief  Devuelve el ancho actual de la terminal, o 80 si no es interactiva.
 * @return Columnas de la terminal, o 80 por defecto.
 */
int term_width(void) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        return (int)ws.ws_col;
    }
    return 80;
}

/*
 * @brief  Imprime el resumen completo de CPU, RAM, swap y datos de la muestra
 *         actual.
 * @param  cfg           configuración activa del monitor.
 * @param  cpu           porcentajes de CPU del último intervalo.
 * @param  mem           métricas actuales de memoria y sistema.
 * @param  sample_index  número de muestra (empieza en 1).
 * @param  elapsed_sec   segundos reales desde la muestra anterior.
 * @return No retorna valor.
 */
void term_render(const Config *cfg,
                 const CpuUsage *cpu,
                 const MemInfo *mem,
                 size_t sample_index,
                 double elapsed_sec) {
    bool tty = ui_is_tty(cfg->plain_mode);
    int w = term_width();

    if (tty) {
        fputs(ANSI_CLEAR_HOME, stdout);
    }

    render_header(mem, w, tty);
    render_cpu_section(cpu, w, tty);
    putchar('\n');
    render_mem_section(mem, tty);
    render_footer(cfg, sample_index, elapsed_sec, w);
    fflush(stdout);
}
