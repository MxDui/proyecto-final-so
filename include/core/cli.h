#ifndef CORE_CLI_H
#define CORE_CLI_H

#include "core/config.h"

/*
 * @brief  Imprime la ayuda con las opciones del programa.
 * @param  prog  nombre del ejecutable (argv[0]).
 * @return No retorna valor.
 */
void cli_print_usage(const char *prog);

/*
 * @brief  Lee las opciones de la línea de comandos en cfg.
 * @param  argc  cantidad de argumentos.
 * @param  argv  arreglo de argumentos.
 * @param  cfg   configuración destino.
 * @return 0 para continuar, 1 si se pidió ayuda (-h), o -1 en error.
 */
int cli_parse_args(int argc, char **argv, Config *cfg);

#endif
