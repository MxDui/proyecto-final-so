#define _POSIX_C_SOURCE 200809L

#include "metrics/cpu.h"
#include "core/procfs.h"

#include <ctype.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * @brief  Lee hasta 8 columnas numéricas de una línea "cpu*". Copia primero la
 *         línea para que sscanf no salte a la siguiente.
 * @param  fields      inicio de los números después de la etiqueta "cpu*".
 * @param  fields_len  longitud de esa parte de la línea.
 * @param  out         estructura donde se guardan los tiempos leídos.
 * @return 0 si se leyeron al menos los 4 campos básicos, -1 si no.
 */
static int parse_cpu_line(const char *fields, size_t fields_len, CpuTimes *out) {
    char line_buf[256];
    size_t copy_len = (fields_len < sizeof(line_buf) - 1U) ? fields_len : (sizeof(line_buf) - 1U);
    memcpy(line_buf, fields, copy_len);
    line_buf[copy_len] = '\0';

    memset(out, 0, sizeof(*out));
    int parsed = sscanf(line_buf,
                        "%" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64
                        " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64,
                        &out->user,
                        &out->nice,
                        &out->system,
                        &out->idle,
                        &out->iowait,
                        &out->irq,
                        &out->softirq,
                        &out->steal);
    return (parsed >= 4) ? 0 : -1;
}

/*
 * @brief  Agrega los tiempos de un núcleo al arreglo dinámico de snap.
 * @param  snap   captura destino.
 * @param  cap    capacidad actual del arreglo cores (crece al doble).
 * @param  times  tiempos del núcleo a insertar.
 * @return 0 si se agregó bien, -1 si falló realloc().
 */
static int append_core(CpuSnapshot *snap, size_t *cap, const CpuTimes *times) {
    if (snap->core_count == *cap) {
        size_t new_cap = (*cap == 0) ? 8U : (*cap * 2U);
        CpuTimes *tmp = realloc(snap->cores, new_cap * sizeof(*tmp));
        if (!tmp) {
            return -1;
        }
        snap->cores = tmp;
        *cap = new_cap;
    }
    snap->cores[snap->core_count++] = *times;
    return 0;
}

/*
 * @brief  Procesa una línea de núcleo ("cpuN ...") y la agrega a out.
 * @param  line      inicio de la línea.
 * @param  line_len  longitud de la línea sin '\n'.
 * @param  out       captura destino.
 * @param  cap       capacidad actual del arreglo cores.
 * @return 0 si todo bien (o si la línea no era válida), -1 si falló memoria.
 */
static int parse_core_entry(const char *line, size_t line_len, CpuSnapshot *out, size_t *cap) {
    const char *sp = line + 3;
    while (sp < line + line_len && isdigit((unsigned char)*sp)) {
        sp++;
    }
    if (sp >= line + line_len || (*sp != ' ' && *sp != '\t')) {
        return 0;
    }

    CpuTimes core_times;
    size_t rem_len = (size_t)((line + line_len) - sp);
    if (parse_cpu_line(sp, rem_len, &core_times) != 0) {
        return 0;
    }
    return append_core(out, cap, &core_times);
}

/*
 * @brief  Recorre /proc/stat línea por línea y guarda el total ("cpu ") y cada
 *         núcleo ("cpuN").
 * @param  buf  texto con el contenido de /proc/stat.
 * @param  out  captura destino (liberar con cpu_snapshot_free()).
 * @return 0 si todo bien, -1 si falla.
 */
int cpu_parse(const char *buf, CpuSnapshot *out) {
    if (!buf || !out) {
        return -1;
    }

    memset(out, 0, sizeof(*out));

    int found_total = 0;
    size_t cap = 0;
    const char *p = buf;

    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        size_t line_len = eol ? (size_t)(eol - p) : strlen(p);

        if (line_len >= 4 && strncmp(p, "cpu", 3) == 0) {
            if (p[3] == ' ' || p[3] == '\t') {
                if (parse_cpu_line(p + 3, line_len - 3U, &out->total) == 0) {
                    found_total = 1;
                }
            } else if (isdigit((unsigned char)p[3])) {
                if (parse_core_entry(p, line_len, out, &cap) != 0) {
                    cpu_snapshot_free(out);
                    return -1;
                }
            }
        }

        if (!eol) {
            break;
        }
        p = eol + 1;
    }

    if (!found_total) {
        cpu_snapshot_free(out);
        return -1;
    }
    return 0;
}

/*
 * @brief  Lee /proc/stat y guarda sus contadores en out.
 * @param  out  captura destino (liberar con cpu_snapshot_free()).
 * @return 0 si todo bien, -1 si falla.
 */
int cpu_read(CpuSnapshot *out) {
    char *buf = procfs_read("/proc/stat", NULL);
    if (!buf) {
        return -1;
    }
    int rc = cpu_parse(buf, out);
    free(buf);
    return rc;
}

/*
 * @brief  Libera los núcleos de snap y la deja en ceros.
 * @param  snap  captura a liberar (acepta NULL).
 * @return No retorna valor.
 */
void cpu_snapshot_free(CpuSnapshot *snap) {
    if (!snap) {
        return;
    }
    free(snap->cores);
    snap->cores = NULL;
    snap->core_count = 0;
}
