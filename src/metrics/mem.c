#define _POSIX_C_SOURCE 200809L

#include "metrics/mem.h"
#include "core/procfs.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysinfo.h>

#ifndef SI_LOAD_SHIFT
#define SI_LOAD_SHIFT 16
#endif

/*
 * @brief  Lee el valor en KiB después de ':' en una línea de /proc/meminfo.
 * @param  line      inicio de la línea.
 * @param  line_len  longitud de la línea sin '\n'.
 * @param  dest      variable destino en KiB.
 * @return 0 si leyó un número válido, -1 si no.
 */
static int parse_kb_value(const char *line, size_t line_len, uint64_t *dest) {
    char line_buf[128];
    size_t copy_len = (line_len < sizeof(line_buf) - 1U) ? line_len : (sizeof(line_buf) - 1U);
    memcpy(line_buf, line, copy_len);
    line_buf[copy_len] = '\0';

    const char *colon = strchr(line_buf, ':');
    if (!colon) {
        return -1;
    }
    uint64_t val = 0;
    if (sscanf(colon + 1, " %" SCNu64, &val) != 1) {
        return -1;
    }
    *dest = val;
    return 0;
}

/*
 * @brief  Asigna el campo de MemInfo que corresponde a una línea de meminfo.
 * @param  line           inicio de la línea.
 * @param  line_len       longitud de la línea sin '\n'.
 * @param  out            estructura destino.
 * @param  has_total      se pone en 1 si la línea trae MemTotal válido.
 * @param  has_available  se pone en 1 si la línea trae MemAvailable válido.
 * @return No retorna valor.
 */
static void parse_meminfo_line(const char *line,
                               size_t line_len,
                               MemInfo *out,
                               int *has_total,
                               int *has_available) {
    if (strncmp(line, "MemTotal:", 9) == 0) {
        if (parse_kb_value(line, line_len, &out->total_kb) == 0) {
            *has_total = 1;
        }
    } else if (strncmp(line, "MemFree:", 8) == 0) {
        parse_kb_value(line, line_len, &out->free_kb);
    } else if (strncmp(line, "MemAvailable:", 13) == 0) {
        if (parse_kb_value(line, line_len, &out->available_kb) == 0) {
            *has_available = 1;
        }
    } else if (strncmp(line, "Buffers:", 8) == 0) {
        parse_kb_value(line, line_len, &out->buffers_kb);
    } else if (strncmp(line, "Cached:", 7) == 0) {
        parse_kb_value(line, line_len, &out->cached_kb);
    } else if (strncmp(line, "SReclaimable:", 13) == 0) {
        parse_kb_value(line, line_len, &out->sreclaimable_kb);
    } else if (strncmp(line, "SwapTotal:", 10) == 0) {
        parse_kb_value(line, line_len, &out->swap_total_kb);
    } else if (strncmp(line, "SwapFree:", 9) == 0) {
        parse_kb_value(line, line_len, &out->swap_free_kb);
    }
}

/*
 * @brief  Calcula usada, disponible acotada y porcentajes de RAM y swap.
 * @param  out            estructura con los campos base ya leídos.
 * @param  has_available  1 si MemAvailable venía en la entrada, 0 si no.
 * @return No retorna valor.
 */
static void compute_mem_totals(MemInfo *out, int has_available) {
    if (!has_available) {
        uint64_t reclaimable = out->free_kb + out->buffers_kb + out->cached_kb + out->sreclaimable_kb;
        out->available_kb = (reclaimable <= out->total_kb) ? reclaimable : out->total_kb;
    } else if (out->available_kb > out->total_kb) {
        out->available_kb = out->total_kb;
    }

    out->used_kb = out->total_kb - out->available_kb;
    out->used_pct = ((double)out->used_kb * 100.0) / (double)out->total_kb;

    if (out->swap_total_kb > 0ULL) {
        if (out->swap_free_kb > out->swap_total_kb) {
            out->swap_free_kb = out->swap_total_kb;
        }
        out->swap_used_kb = out->swap_total_kb - out->swap_free_kb;
        out->swap_used_pct = ((double)out->swap_used_kb * 100.0) / (double)out->swap_total_kb;
    } else {
        out->swap_free_kb = 0ULL;
        out->swap_used_kb = 0ULL;
        out->swap_used_pct = 0.0;
    }
}

/*
 * @brief  Copia los datos generales del sistema obtenidos con sysinfo() en out.
 * @param  out  estructura destino.
 * @return No retorna valor.
 */
static void fill_sysinfo(MemInfo *out) {
    struct sysinfo si;
    if (sysinfo(&si) != 0) {
        return;
    }

    double scale = (double)(1UL << SI_LOAD_SHIFT);
    out->uptime_sec = si.uptime;
    out->total_procs = si.procs;
    out->load_avg[0] = (double)si.loads[0] / scale;
    out->load_avg[1] = (double)si.loads[1] / scale;
    out->load_avg[2] = (double)si.loads[2] / scale;

    uint64_t unit = (si.mem_unit > 0U) ? (uint64_t)si.mem_unit : 1ULL;
    out->sysinfo_total_kb = ((uint64_t)si.totalram * unit) / 1024ULL;
    out->sysinfo_free_kb = ((uint64_t)si.freeram * unit) / 1024ULL;
}

/*
 * @brief  Interpreta /proc/meminfo y calcula RAM y swap (usada, disponible y
 *         porcentajes).
 * @param  buf  texto con el contenido de /proc/meminfo.
 * @param  out  estructura donde se guardan las métricas.
 * @return 0 si todo bien, -1 si falta MemTotal o los datos no son válidos.
 */
int mem_parse(const char *buf, MemInfo *out) {
    if (!buf || !out) {
        return -1;
    }

    int has_total = 0;
    int has_available = 0;
    const char *p = buf;

    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        size_t line_len = eol ? (size_t)(eol - p) : strlen(p);
        parse_meminfo_line(p, line_len, out, &has_total, &has_available);
        if (!eol) {
            break;
        }
        p = eol + 1;
    }

    if (!has_total || out->total_kb == 0ULL) {
        return -1;
    }

    compute_mem_totals(out, has_available);
    return 0;
}

/*
 * @brief  Llena out con datos de sysinfo() (tiempo encendido, procesos, carga)
 *         y /proc/meminfo.
 * @param  out  estructura destino (se limpia antes de llenarla).
 * @return 0 si todo bien, -1 si falla la lectura o el análisis.
 */
int mem_read(MemInfo *out) {
    if (!out) {
        return -1;
    }

    memset(out, 0, sizeof(*out));
    fill_sysinfo(out);

    char *buf = procfs_read("/proc/meminfo", NULL);
    if (!buf) {
        return -1;
    }

    int rc = mem_parse(buf, out);
    free(buf);
    return rc;
}
