#ifndef METRICS_CPU_H
#define METRICS_CPU_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t user;
    uint64_t nice;
    uint64_t system;
    uint64_t idle;
    uint64_t iowait;
    uint64_t irq;
    uint64_t softirq;
    uint64_t steal;
} CpuTimes;

typedef struct {
    CpuTimes total;
    CpuTimes *cores;
    size_t core_count;
} CpuSnapshot;

typedef struct {
    double total_pct;
    double user_pct;
    double system_pct;
    double iowait_pct;
    double idle_pct;
    double *core_pcts;
    size_t core_count;
} CpuUsage;

/*
 * @brief  Interpreta el contenido de /proc/stat y llena out con el total y
 *         cada núcleo.
 * @param  buf  texto con el contenido de /proc/stat.
 * @param  out  captura destino (liberar con cpu_snapshot_free()).
 * @return 0 si todo bien, -1 si falla.
 */
int cpu_parse(const char *buf, CpuSnapshot *out);

/*
 * @brief  Lee /proc/stat y llena out con los tiempos actuales de CPU.
 * @param  out  captura destino (liberar con cpu_snapshot_free()).
 * @return 0 si todo bien, -1 si falla.
 */
int cpu_read(CpuSnapshot *out);

/*
 * @brief  Libera los núcleos de snap y deja la estructura en ceros.
 * @param  snap  captura a liberar (acepta NULL).
 * @return No retorna valor.
 */
void cpu_snapshot_free(CpuSnapshot *snap);

/*
 * @brief  Calcula los porcentajes de CPU (total y por núcleo) entre prev y cur.
 * @param  prev  captura anterior.
 * @param  cur   captura actual.
 * @param  out   porcentajes calculados (liberar con cpu_usage_free()).
 * @return 0 si todo bien, -1 si falla.
 */
int cpu_compute(const CpuSnapshot *prev, const CpuSnapshot *cur, CpuUsage *out);

/*
 * @brief  Libera el arreglo de porcentajes por núcleo de usage.
 * @param  usage  estructura a liberar (acepta NULL).
 * @return No retorna valor.
 */
void cpu_usage_free(CpuUsage *usage);

#endif
