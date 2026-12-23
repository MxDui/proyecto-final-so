#ifndef METRICS_MEM_H
#define METRICS_MEM_H

#include <stdint.h>

typedef struct {
    uint64_t total_kb;
    uint64_t free_kb;
    uint64_t available_kb;
    uint64_t buffers_kb;
    uint64_t cached_kb;
    uint64_t sreclaimable_kb;
    uint64_t used_kb;
    uint64_t swap_total_kb;
    uint64_t swap_free_kb;
    uint64_t swap_used_kb;
    double used_pct;
    double swap_used_pct;
    long uptime_sec;
    uint16_t total_procs;
    double load_avg[3];
    uint64_t sysinfo_total_kb;
    uint64_t sysinfo_free_kb;
} MemInfo;

/*
 * @brief  Interpreta el texto de /proc/meminfo y calcula en out la RAM y el
 *         swap (usada, disponible y porcentajes).
 * @param  buf  texto con el contenido de /proc/meminfo.
 * @param  out  estructura donde se guardan las métricas.
 * @return 0 si todo bien, -1 si falta MemTotal o los datos no son válidos.
 */
int mem_parse(const char *buf, MemInfo *out);

/*
 * @brief  Lee la memoria y el estado general del sistema combinando sysinfo()
 *         con /proc/meminfo.
 * @param  out  estructura destino (se limpia antes de llenarla).
 * @return 0 si todo bien, -1 si falla la lectura o el análisis.
 */
int mem_read(MemInfo *out);

#endif
