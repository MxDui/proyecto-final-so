#define _POSIX_C_SOURCE 200809L

#include "metrics/cpu.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>

/*
 * @brief  Comprueba que todos los campos de CPU sumen 100% y se repartan bien
 *         entre dos capturas.
 * @return 0 si pasa, 1 si falla.
 */
static int test_conservation_all_fields(void) {
    const char *s1_txt =
        "cpu  100 50 200 1000 100 10 20 5\n"
        "cpu0 50 25 100 500 50 5 10 0\n"
        "cpu1 50 25 100 500 50 5 10 5\n";
    const char *s2_txt =
        "cpu  120 60 210 1025 115 15 25 15\n"
        "cpu0 60 30 105 510 55 10 10 0\n"
        "cpu1 60 30 105 515 60 5 15 15\n";

    CpuSnapshot s1, s2;
    ASSERT_TRUE(cpu_parse(s1_txt, &s1) == 0);
    ASSERT_TRUE(cpu_parse(s2_txt, &s2) == 0);

    CpuUsage u;
    ASSERT_TRUE(cpu_compute(&s1, &s2, &u) == 0);

    ASSERT_NEAR(u.total_pct + u.iowait_pct + u.idle_pct, 100.0, 1e-6);
    ASSERT_NEAR(u.total_pct - (u.user_pct + u.system_pct), 10.0, 1e-6);
    ASSERT_NEAR(u.total_pct, 60.0, 1e-6);
    ASSERT_NEAR(u.user_pct, 30.0, 1e-6);
    ASSERT_NEAR(u.system_pct, 20.0, 1e-6);
    ASSERT_NEAR(u.iowait_pct, 15.0, 1e-6);
    ASSERT_NEAR(u.idle_pct, 25.0, 1e-6);

    ASSERT_TRUE(u.core_count == 2);
    ASSERT_NEAR(u.core_pcts[0], 62.5, 0.01);
    ASSERT_NEAR(u.core_pcts[1], 58.3333, 0.01);

    cpu_usage_free(&u);
    cpu_snapshot_free(&s1);
    cpu_snapshot_free(&s2);
    return 0;
}

/*
 * @brief  Si una línea tiene solo 4 columnas, no debe leer números de la
 *         siguiente.
 * @return 0 si pasa, 1 si falla.
 */
static int test_line_isolation_four_columns(void) {
    const char *buf =
        "cpu 10 20 30 40\n"
        "999 888 777 666\n"
        "cpu0 5 10 15 20\n";

    CpuSnapshot s;
    ASSERT_TRUE(cpu_parse(buf, &s) == 0);
    ASSERT_TRUE(s.total.user == 10ULL);
    ASSERT_TRUE(s.total.nice == 20ULL);
    ASSERT_TRUE(s.total.system == 30ULL);
    ASSERT_TRUE(s.total.idle == 40ULL);
    ASSERT_TRUE(s.total.iowait == 0ULL);
    ASSERT_TRUE(s.total.irq == 0ULL);
    ASSERT_TRUE(s.core_count == 1);
    ASSERT_TRUE(s.cores[0].idle == 20ULL);

    cpu_snapshot_free(&s);
    return 0;
}

/*
 * @brief  Casos límite: sin cambio entre muestras, contadores que bajan,
 *         distinto número de núcleos y NULL.
 * @return 0 si pasa, 1 si falla.
 */
static int test_edge_and_safety_invariants(void) {
    const char *same =
        "cpu  500 0 100 400 0 0 0 0\n"
        "cpu0 500 0 100 400 0 0 0 0\n";
    CpuSnapshot a, b;
    ASSERT_TRUE(cpu_parse(same, &a) == 0);
    ASSERT_TRUE(cpu_parse(same, &b) == 0);
    CpuUsage u;
    ASSERT_TRUE(cpu_compute(&a, &b, &u) == 0);
    ASSERT_NEAR(u.total_pct, 0.0, 1e-6);
    ASSERT_NEAR(u.idle_pct, 100.0, 1e-6);
    ASSERT_NEAR(u.core_pcts[0], 0.0, 1e-6);
    cpu_usage_free(&u);
    cpu_snapshot_free(&a);
    cpu_snapshot_free(&b);

    const char *high = "cpu 1000 0 500 2000 0 0 0 0\ncpu0 500 0 200 1000 0 0 0 0\ncpu1 500 0 300 1000 0 0 0 0\n";
    const char *low  = "cpu  900 0 500 2100 0 0 0 0\ncpu0 400 0 200 1050 0 0 0 0\n";
    ASSERT_TRUE(cpu_parse(high, &a) == 0);
    ASSERT_TRUE(cpu_parse(low, &b) == 0);
    ASSERT_TRUE(cpu_compute(&a, &b, &u) == 0);
    ASSERT_TRUE(u.core_count == 1);
    ASSERT_NEAR(u.total_pct, 0.0, 1e-6);
    ASSERT_NEAR(u.idle_pct, 100.0, 1e-6);
    ASSERT_NEAR(u.core_pcts[0], 0.0, 1e-6);

    cpu_usage_free(&u);
    cpu_usage_free(&u);
    cpu_snapshot_free(&a);
    cpu_snapshot_free(&a);
    cpu_snapshot_free(&b);
    ASSERT_TRUE(cpu_parse(NULL, &a) == -1);
    ASSERT_TRUE(cpu_parse("intr 123\nctxt 456\n", &a) == -1);
    ASSERT_TRUE(cpu_compute(NULL, &b, &u) == -1);
    return 0;
}

/*
 * @brief  Prueba el crecimiento del arreglo de núcleos con 16 núcleos
 *         simulados.
 * @return 0 si pasa, 1 si falla.
 */
static int test_many_cores_realloc(void) {
    char buf[2048];
    int pos = snprintf(buf, sizeof(buf), "cpu 1600 0 0 1600 0 0 0 0\n");
    for (int i = 0; i < 16; i++) {
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos,
                        "cpu%d %d 0 0 %d 0 0 0 0\n", i, (i + 1) * 10, 100 - i);
    }

    CpuSnapshot s;
    ASSERT_TRUE(cpu_parse(buf, &s) == 0);
    ASSERT_TRUE(s.core_count == 16);
    for (size_t i = 0; i < 16; i++) {
        ASSERT_TRUE(s.cores[i].user == (uint64_t)((i + 1U) * 10U));
        ASSERT_TRUE(s.cores[i].idle == (uint64_t)(100U - i));
    }
    cpu_snapshot_free(&s);
    return 0;
}

/*
 * @brief  Corre las pruebas de metrics/cpu.
 * @return Número de fallos (0 si todas pasan).
 */
int test_cpu(void) {
    int failures = 0;
    failures += test_conservation_all_fields();
    failures += test_line_isolation_four_columns();
    failures += test_edge_and_safety_invariants();
    failures += test_many_cores_realloc();
    failures += test_cpu_live_workload();
    return failures;
}
