#define _POSIX_C_SOURCE 200809L

#include "core/cli.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/*
 * @brief  Convierte una cadena a entero dentro del rango [min, max].
 * @param  text  texto a convertir.
 * @param  min   límite inferior permitido.
 * @param  max   límite superior permitido.
 * @param  out   entero convertido en caso de éxito.
 * @return 0 si es válido, -1 si no es entero o sale de rango.
 */
static int parse_int_in_range(const char *text, long min, long max, int *out) {
    char *end = NULL;
    long val = strtol(text, &end, 10);
    if (!end || *end != '\0' || val < min || val > max) {
        return -1;
    }
    *out = (int)val;
    return 0;
}

/*
 * @brief  Imprime la ayuda con las opciones del programa.
 * @param  prog  nombre del ejecutable (argv[0]).
 * @return No retorna valor.
 */
void cli_print_usage(const char *prog) {
    printf("Uso: %s [opciones]\n"
           "Monitor en tiempo real de CPU y memoria en Linux\n\n"
           "Opciones:\n"
           "  -i <ms>   Intervalo de actualización en milisegundos (%d-%d, por defecto %d)\n"
           "  -n <num>  Número de muestras antes de terminar (0 = infinito)\n"
           "  -1        Captura una sola muestra (250 ms de delta de CPU) y termina\n"
           "  -p        Modo texto plano (sin limpiar pantalla ni colores ANSI)\n"
           "  -h        Muestra esta ayuda\n",
           prog,
           MONIGEN_MIN_INTERVAL_MS,
           MONIGEN_MAX_INTERVAL_MS,
           MONIGEN_DEFAULT_INTERVAL_MS);
}

/*
 * @brief  Lee las opciones de la línea de comandos en cfg.
 * @param  argc  cantidad de argumentos.
 * @param  argv  arreglo de argumentos.
 * @param  cfg   configuración destino.
 * @return 0 para continuar, 1 si se pidió ayuda (-h), o -1 en error.
 */
int cli_parse_args(int argc, char **argv, Config *cfg) {
    cfg->interval_ms = MONIGEN_DEFAULT_INTERVAL_MS;
    cfg->max_samples = 0;
    cfg->once_mode = false;
    cfg->plain_mode = false;

    bool custom_interval = false;
    int opt;
    while ((opt = getopt(argc, argv, "i:n:1ph")) != -1) {
        switch (opt) {
        case 'i':
            if (parse_int_in_range(optarg, MONIGEN_MIN_INTERVAL_MS,
                                   MONIGEN_MAX_INTERVAL_MS, &cfg->interval_ms) != 0) {
                fprintf(stderr, "Error: intervalo inválido '%s' (rango %d-%d ms)\n",
                        optarg, MONIGEN_MIN_INTERVAL_MS, MONIGEN_MAX_INTERVAL_MS);
                return -1;
            }
            custom_interval = true;
            break;
        case 'n':
            if (parse_int_in_range(optarg, 0, 1000000000L, &cfg->max_samples) != 0) {
                fprintf(stderr, "Error: cantidad de muestras inválida '%s'\n", optarg);
                return -1;
            }
            break;
        case '1':
            cfg->once_mode = true;
            cfg->max_samples = 1;
            if (!custom_interval) {
                cfg->interval_ms = 250;
            }
            break;
        case 'p':
            cfg->plain_mode = true;
            break;
        case 'h':
            cli_print_usage(argv[0]);
            return 1;
        default:
            cli_print_usage(argv[0]);
            return -1;
        }
    }

    return 0;
}
