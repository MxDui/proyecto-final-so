#ifndef UI_FORMAT_H
#define UI_FORMAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ANSI_RESET       "\033[0m"
#define ANSI_BOLD        "\033[1m"
#define ANSI_DIM         "\033[2m"
#define ANSI_CYAN        "\033[36m"
#define ANSI_GREEN       "\033[32m"
#define ANSI_YELLOW      "\033[33m"
#define ANSI_RED         "\033[31m"
#define ANSI_HIDE_CURSOR "\033[?25l"
#define ANSI_SHOW_CURSOR "\033[?25h"
#define ANSI_CLEAR_HOME  "\033[2J\033[H"

/*
 * @brief  Indica si conviene usar colores y códigos ANSI (terminal real y sin
 *         modo plano).
 * @param  plain_mode  true si se pidió modo texto plano.
 * @return true si stdout es una terminal interactiva y no hay modo plano.
 */
bool ui_is_tty(bool plain_mode);

/*
 * @brief  Formatea la fecha y hora local actual como "YYYY-MM-DD HH:MM:SS".
 * @param  buf   arreglo destino para el texto.
 * @param  size  tamaño de buf en bytes.
 * @return No retorna valor.
 */
void ui_format_now(char *buf, size_t size);

/*
 * @brief  Convierte una cantidad en KiB a KiB, MiB o GiB.
 * @param  kb    cantidad en KiB.
 * @param  buf   arreglo destino para el texto.
 * @param  size  tamaño de buf en bytes.
 * @return No retorna valor.
 */
void ui_format_kib(uint64_t kb, char *buf, size_t size);

/*
 * @brief  Convierte segundos de actividad a "HH:MM:SS" o "Xd HH:MM:SS".
 * @param  sec   segundos encendido.
 * @param  buf   arreglo destino para el texto.
 * @param  size  tamaño de buf en bytes.
 * @return No retorna valor.
 */
void ui_format_uptime(long sec, char *buf, size_t size);

/*
 * @brief  Imprime una barra [####----] del ancho dado según el porcentaje.
 * @param  pct        porcentaje a mostrar (se acota entre 0 y 100).
 * @param  width      ancho interno de la barra en caracteres.
 * @param  use_color  true para pintar la barra con color ANSI.
 * @return No retorna valor.
 */
void ui_print_bar(double pct, int width, bool use_color);

/*
 * @brief  Imprime una línea separadora de '=', entre 60 y 100 columnas.
 * @param  width  ancho actual de la terminal.
 * @return No retorna valor.
 */
void ui_print_rule(int width);

#endif
