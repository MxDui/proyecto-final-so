#define _POSIX_C_SOURCE 200809L

#include "ui/format.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/*
 * @brief  Indica si conviene usar colores y códigos ANSI (terminal real y sin
 *         modo plano).
 * @param  plain_mode  true si se pidió modo texto plano.
 * @return true si stdout es una terminal interactiva y no hay modo plano.
 */
bool ui_is_tty(bool plain_mode) {
    return !plain_mode && (isatty(STDOUT_FILENO) == 1);
}

/*
 * @brief  Formatea la fecha y hora local actual como "YYYY-MM-DD HH:MM:SS".
 * @param  buf   arreglo destino para el texto.
 * @param  size  tamaño de buf en bytes.
 * @return No retorna valor.
 */
void ui_format_now(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm tm_now;
    if (localtime_r(&now, &tm_now) != NULL) {
        strftime(buf, size, "%Y-%m-%d %H:%M:%S", &tm_now);
    } else if (size > 0) {
        snprintf(buf, size, "00:00:00");
    }
}

/*
 * @brief  Color según el porcentaje de uso: rojo (>= 80%), amarillo (>= 50%) o
 *         verde.
 * @param  pct  porcentaje entre 0.0 y 100.0.
 * @return Código ANSI del color correspondiente.
 */
static const char *color_for_pct(double pct) {
    if (pct >= 80.0) {
        return ANSI_RED;
    }
    if (pct >= 50.0) {
        return ANSI_YELLOW;
    }
    return ANSI_GREEN;
}

/*
 * @brief  Convierte una cantidad en KiB a KiB, MiB o GiB.
 * @param  kb    cantidad en KiB.
 * @param  buf   arreglo destino para el texto.
 * @param  size  tamaño de buf en bytes.
 * @return No retorna valor.
 */
void ui_format_kib(uint64_t kb, char *buf, size_t size) {
    if (kb >= 1024ULL * 1024ULL) {
        snprintf(buf, size, "%.2f GiB", (double)kb / (1024.0 * 1024.0));
    } else if (kb >= 1024ULL) {
        snprintf(buf, size, "%.1f MiB", (double)kb / 1024.0);
    } else {
        snprintf(buf, size, "%llu KiB", (unsigned long long)kb);
    }
}

/*
 * @brief  Convierte segundos de actividad a "HH:MM:SS" o "Xd HH:MM:SS".
 * @param  sec   segundos encendido.
 * @param  buf   arreglo destino para el texto.
 * @param  size  tamaño de buf en bytes.
 * @return No retorna valor.
 */
void ui_format_uptime(long sec, char *buf, size_t size) {
    if (sec < 0) {
        sec = 0;
    }
    long days = sec / 86400;
    long hours = (sec % 86400) / 3600;
    long mins = (sec % 3600) / 60;
    long rem = sec % 60;

    if (days > 0) {
        snprintf(buf, size, "%ldd %02ld:%02ld:%02ld", days, hours, mins, rem);
    } else {
        snprintf(buf, size, "%02ld:%02ld:%02ld", hours, mins, rem);
    }
}

/*
 * @brief  Imprime una barra [####----] del ancho dado según el porcentaje.
 * @param  pct        porcentaje a mostrar (se acota entre 0 y 100).
 * @param  width      ancho interno de la barra en caracteres.
 * @param  use_color  true para pintar la barra con color ANSI.
 * @return No retorna valor.
 */
void ui_print_bar(double pct, int width, bool use_color) {
    if (pct < 0.0) {
        pct = 0.0;
    } else if (pct > 100.0) {
        pct = 100.0;
    }
    int filled = (int)((pct / 100.0) * (double)width + 0.5);
    if (filled > width) {
        filled = width;
    }

    putchar('[');
    if (use_color) {
        fputs(color_for_pct(pct), stdout);
    }
    for (int i = 0; i < width; i++) {
        putchar(i < filled ? '#' : '-');
    }
    if (use_color) {
        fputs(ANSI_RESET, stdout);
    }
    putchar(']');
}

/*
 * @brief  Imprime una línea separadora de '=', entre 60 y 100 columnas.
 * @param  width  ancho actual de la terminal.
 * @return No retorna valor.
 */
void ui_print_rule(int width) {
    int n = (width > 100) ? 100 : (width < 60 ? 60 : width);
    for (int i = 0; i < n; i++) {
        putchar('=');
    }
    putchar('\n');
}
