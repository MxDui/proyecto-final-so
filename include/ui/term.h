#ifndef UI_TERM_H
#define UI_TERM_H

#include <stdbool.h>
#include <stddef.h>

#include "core/config.h"
#include "metrics/cpu.h"
#include "metrics/mem.h"

/*
 * @brief  Oculta el cursor si stdout es una terminal y no está el modo plano.
 * @param  plain_mode  true para desactivar códigos ANSI.
 * @return No retorna valor.
 */
void term_init(bool plain_mode);

/*
 * @brief  Restaura el cursor y los colores antes de salir.
 * @param  plain_mode  true si el monitor corrió en modo plano.
 * @return No retorna valor.
 */
void term_cleanup(bool plain_mode);

/*
 * @brief  Consulta el ancho actual de la terminal en columnas.
 * @return Columnas de la terminal, o 80 si stdout no es una terminal.
 */
int term_width(void);

/*
 * @brief  Imprime en pantalla el resumen de CPU, RAM, swap y datos de la
 *         muestra actual.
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
                 double elapsed_sec);

#endif
