#include "metrics/cpu.h"

#include <stdlib.h>
#include <string.h>

/*
 * @brief  Resta cur - prev sin bajar de 0 si el contador retrocedió o no avanzó.
 * @param  cur   valor actual del contador.
 * @param  prev  valor anterior del contador.
 * @return cur - prev si cur >= prev, o 0 en otro caso.
 */
static uint64_t safe_delta(uint64_t cur, uint64_t prev) {
    return (cur >= prev) ? (cur - prev) : 0ULL;
}

/*
 * @brief  Calcula las diferencias por campo entre dos estructuras CpuTimes.
 * @param  prev   contadores anteriores.
 * @param  cur    contadores actuales.
 * @param  delta  diferencias resultantes.
 * @return No retorna valor.
 */
static void compute_deltas(const CpuTimes *prev, const CpuTimes *cur, CpuTimes *delta) {
    delta->user = safe_delta(cur->user, prev->user);
    delta->nice = safe_delta(cur->nice, prev->nice);
    delta->system = safe_delta(cur->system, prev->system);
    delta->idle = safe_delta(cur->idle, prev->idle);
    delta->iowait = safe_delta(cur->iowait, prev->iowait);
    delta->irq = safe_delta(cur->irq, prev->irq);
    delta->softirq = safe_delta(cur->softirq, prev->softirq);
    delta->steal = safe_delta(cur->steal, prev->steal);
}

/*
 * @brief  Calcula el porcentaje de tiempo activo de un núcleo entre prev y cur.
 * @param  prev  tiempos del núcleo en la muestra anterior.
 * @param  cur   tiempos del núcleo en la muestra actual.
 * @return Porcentaje entre 0.0 y 100.0 (0.0 si no hubo avance).
 */
static double core_active_pct(const CpuTimes *prev, const CpuTimes *cur) {
    CpuTimes d;
    compute_deltas(prev, cur, &d);

    uint64_t idle_all = d.idle + d.iowait;
    uint64_t active = d.user + d.nice + d.system + d.irq + d.softirq + d.steal;
    uint64_t total = idle_all + active;

    if (total == 0ULL) {
        return 0.0;
    }
    return ((double)active * 100.0) / (double)total;
}

/*
 * @brief  Calcula los porcentajes globales de CPU a partir de prev y cur.
 * @param  prev  tiempos globales anteriores.
 * @param  cur   tiempos globales actuales.
 * @param  out   estructura donde se escriben los porcentajes globales.
 * @return No retorna valor.
 */
static void compute_global_pcts(const CpuTimes *prev, const CpuTimes *cur, CpuUsage *out) {
    CpuTimes d;
    compute_deltas(prev, cur, &d);

    uint64_t idle_all = d.idle + d.iowait;
    uint64_t active = d.user + d.nice + d.system + d.irq + d.softirq + d.steal;
    uint64_t total = idle_all + active;

    if (total == 0ULL) {
        out->idle_pct = 100.0;
        return;
    }

    double denom = (double)total;
    out->total_pct = ((double)active * 100.0) / denom;
    out->user_pct = ((double)(d.user + d.nice) * 100.0) / denom;
    out->system_pct = ((double)(d.system + d.irq + d.softirq) * 100.0) / denom;
    out->iowait_pct = ((double)d.iowait * 100.0) / denom;
    out->idle_pct = ((double)d.idle * 100.0) / denom;
}

/*
 * @brief  Calcula los porcentajes globales y por núcleo a partir de prev y cur.
 * @param  prev  captura anterior.
 * @param  cur   captura actual.
 * @param  out   porcentajes calculados (liberar con cpu_usage_free()).
 * @return 0 si todo bien, -1 si falla.
 */
int cpu_compute(const CpuSnapshot *prev, const CpuSnapshot *cur, CpuUsage *out) {
    if (!prev || !cur || !out) {
        return -1;
    }

    memset(out, 0, sizeof(*out));
    compute_global_pcts(&prev->total, &cur->total, out);

    size_t cores = (prev->core_count < cur->core_count) ? prev->core_count : cur->core_count;
    if (cores > 0) {
        out->core_pcts = calloc(cores, sizeof(*out->core_pcts));
        if (!out->core_pcts) {
            return -1;
        }
        out->core_count = cores;
        for (size_t i = 0; i < cores; i++) {
            out->core_pcts[i] = core_active_pct(&prev->cores[i], &cur->cores[i]);
        }
    }

    return 0;
}

/*
 * @brief  Libera el arreglo de porcentajes por núcleo de usage.
 * @param  usage  estructura a liberar (acepta NULL).
 * @return No retorna valor.
 */
void cpu_usage_free(CpuUsage *usage) {
    if (!usage) {
        return;
    }
    free(usage->core_pcts);
    usage->core_pcts = NULL;
    usage->core_count = 0;
}
