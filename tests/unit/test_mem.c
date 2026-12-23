#define _POSIX_C_SOURCE 200809L

#include "metrics/mem.h"
#include "test.h"

#include <unistd.h>

/*
 * @brief  Verifica los invariantes de m: usada + disponible == total (RAM y
 *         swap).
 * @param  m  estructura MemInfo a revisar.
 * @return 0 si todos se cumplen, 1 si alguno falla.
 */
static int assert_mem_accounting_invariants(const MemInfo *m) {
    ASSERT_TRUE(m->total_kb > 0ULL);
    ASSERT_TRUE(m->available_kb <= m->total_kb);
    ASSERT_TRUE(m->used_kb <= m->total_kb);
    ASSERT_TRUE(m->used_kb + m->available_kb == m->total_kb);
    ASSERT_NEAR(m->used_pct, ((double)m->used_kb * 100.0) / (double)m->total_kb, 1e-6);

    ASSERT_TRUE(m->swap_free_kb <= m->swap_total_kb);
    ASSERT_TRUE(m->swap_used_kb + m->swap_free_kb == m->swap_total_kb);
    if (m->swap_total_kb > 0ULL) {
        ASSERT_NEAR(m->swap_used_pct,
                    ((double)m->swap_used_kb * 100.0) / (double)m->swap_total_kb,
                    1e-6);
    } else {
        ASSERT_NEAR(m->swap_used_pct, 0.0, 1e-6);
    }
    return 0;
}

/*
 * @brief  Prueba la lectura con claves desordenadas y sin salto de línea al
 *         final.
 * @return 0 si pasa, 1 si falla.
 */
static int test_parse_standard_and_unordered(void) {
    const char *meminfo =
        "SwapFree:        3000000 kB\n"
        "Cached:          3000000 kB\n"
        "MemAvailable:    6000000 kB\n"
        "MemFree:         2000000 kB\n"
        "Buffers:          500000 kB\n"
        "SReclaimable:     500000 kB\n"
        "SwapTotal:       4000000 kB\n"
        "MemTotal:       16000000 kB";

    MemInfo m = {0};
    ASSERT_TRUE(mem_parse(meminfo, &m) == 0);
    if (assert_mem_accounting_invariants(&m) != 0) {
        return 1;
    }
    ASSERT_TRUE(m.used_kb == 10000000ULL);
    ASSERT_NEAR(m.used_pct, 62.5, 1e-6);
    ASSERT_TRUE(m.swap_used_kb == 1000000ULL);
    ASSERT_NEAR(m.swap_used_pct, 25.0, 1e-6);
    return 0;
}

/*
 * @brief  Verifica el cálculo cuando falta MemAvailable y cuando no hay swap.
 * @return 0 si pasa, 1 si falla.
 */
static int test_parse_fallback_without_available(void) {
    const char *meminfo =
        "MemTotal:        8000000 kB\n"
        "MemFree:         1000000 kB\n"
        "Buffers:          500000 kB\n"
        "Cached:          2000000 kB\n"
        "SReclaimable:     500000 kB\n"
        "SwapTotal:             0 kB\n"
        "SwapFree:              0 kB\n";

    MemInfo m = {0};
    ASSERT_TRUE(mem_parse(meminfo, &m) == 0);
    if (assert_mem_accounting_invariants(&m) != 0) {
        return 1;
    }
    ASSERT_TRUE(m.available_kb == 4000000ULL);
    ASSERT_TRUE(m.used_kb == 4000000ULL);
    ASSERT_NEAR(m.used_pct, 50.0, 1e-6);
    return 0;
}

/*
 * @brief  Verifica que valores mayores al total se acoten y se rechacen
 *         entradas inválidas.
 * @return 0 si pasa, 1 si falla.
 */
static int test_clamping_and_malformed_inputs(void) {
    const char *overflow_input =
        "MemTotal:        4000000 kB\n"
        "MemAvailable:    9999999 kB\n"
        "SwapTotal:       1000000 kB\n"
        "SwapFree:        5000000 kB\n";

    MemInfo m = {0};
    ASSERT_TRUE(mem_parse(overflow_input, &m) == 0);
    if (assert_mem_accounting_invariants(&m) != 0) {
        return 1;
    }
    ASSERT_TRUE(m.available_kb == 4000000ULL);
    ASSERT_TRUE(m.used_kb == 0ULL);
    ASSERT_NEAR(m.used_pct, 0.0, 1e-6);
    ASSERT_TRUE(m.swap_free_kb == 1000000ULL);
    ASSERT_TRUE(m.swap_used_kb == 0ULL);

    MemInfo bad = {0};
    ASSERT_TRUE(mem_parse("MemTotal: 0 kB\nMemFree: 0 kB\n", &bad) == -1);
    ASSERT_TRUE(mem_parse("MemFree: 1000 kB\n", &bad) == -1);
    ASSERT_TRUE(mem_parse("MemTotal:\n999999 kB\n", &bad) == -1);
    ASSERT_TRUE(mem_parse(NULL, &bad) == -1);
    ASSERT_TRUE(mem_parse("MemTotal: 100 kB\n", NULL) == -1);
    return 0;
}

/*
 * @brief  Prueba en vivo: compara /proc/meminfo contra sysinfo() y sysconf().
 * @return 0 si pasa, 1 si falla.
 */
static int test_live_cross_check_invariants(void) {
    MemInfo mem;
    ASSERT_TRUE(mem_read(&mem) == 0);

    if (assert_mem_accounting_invariants(&mem) != 0) {
        return 1;
    }

    ASSERT_TRUE(mem.uptime_sec > 0);
    ASSERT_TRUE(mem.total_procs >= 2);
    ASSERT_TRUE(mem.load_avg[0] >= 0.0 && mem.load_avg[1] >= 0.0 && mem.load_avg[2] >= 0.0);
    ASSERT_TRUE(mem.sysinfo_total_kb > 0ULL);
    double sysinfo_diff = fabs((double)mem.total_kb - (double)mem.sysinfo_total_kb) /
                          (double)mem.total_kb;
    ASSERT_TRUE(sysinfo_diff < 0.01);

    long phys_pages = sysconf(_SC_PHYS_PAGES);
    long page_size = sysconf(_SC_PAGESIZE);
    ASSERT_TRUE(phys_pages > 0 && page_size > 0);
    uint64_t sysconf_total_kb = ((uint64_t)phys_pages * (uint64_t)page_size) / 1024ULL;
    double sysconf_diff = fabs((double)mem.total_kb - (double)sysconf_total_kb) /
                          (double)mem.total_kb;
    ASSERT_TRUE(sysconf_diff < 0.01);

    double free_diff = fabs((double)mem.free_kb - (double)mem.sysinfo_free_kb) /
                       (double)mem.total_kb;
    ASSERT_TRUE(free_diff < 0.05);

    return 0;
}

/*
 * @brief  Corre las pruebas de metrics/mem.
 * @return Número de fallos (0 si todas pasan).
 */
int test_mem(void) {
    int failures = 0;
    failures += test_parse_standard_and_unordered();
    failures += test_parse_fallback_without_available();
    failures += test_clamping_and_malformed_inputs();
    failures += test_live_cross_check_invariants();
    return failures;
}
