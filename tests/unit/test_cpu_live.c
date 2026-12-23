#define _POSIX_C_SOURCE 200809L

#include "metrics/cpu.h"
#include "test.h"

#include <time.h>
#include <unistd.h>

/*
 * @brief  Genera carga real de CPU durante el tiempo indicado en milisegundos.
 * @param  ms  duración aproximada de la carga en milisegundos.
 * @return No retorna valor.
 */
static void burn_cpu_ms(double ms) {
    struct timespec t0, now;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    volatile uint64_t sink = 0;

    for (;;) {
        for (int i = 0; i < 50000; i++) {
            sink += (uint64_t)i * 3ULL;
        }
        clock_gettime(CLOCK_MONOTONIC, &now);
        double dt_ms = (double)(now.tv_sec - t0.tv_sec) * 1000.0 +
                       (double)(now.tv_nsec - t0.tv_nsec) / 1e6;
        if (dt_ms >= ms) {
            break;
        }
    }
    (void)sink;
}

/*
 * @brief  Prueba en vivo con /proc/stat: verifica el número de núcleos, genera
 *         carga por 150 ms y comprueba que se registre uso de CPU y sume 100%.
 * @return 0 si pasa, 1 si falla.
 */
int test_cpu_live_workload(void) {
    long online_cpus = sysconf(_SC_NPROCESSORS_ONLN);
    ASSERT_TRUE(online_cpus >= 1);

    CpuSnapshot prev, cur;
    ASSERT_TRUE(cpu_read(&prev) == 0);
    ASSERT_TRUE(prev.core_count == (size_t)online_cpus);

    burn_cpu_ms(150.0);

    ASSERT_TRUE(cpu_read(&cur) == 0);
    ASSERT_TRUE(cur.core_count == (size_t)online_cpus);

    CpuUsage u;
    ASSERT_TRUE(cpu_compute(&prev, &cur, &u) == 0);

    ASSERT_NEAR(u.total_pct + u.iowait_pct + u.idle_pct, 100.0, 0.05);
    ASSERT_TRUE(u.user_pct + u.system_pct <= u.total_pct + 0.05);

    double core_sum = 0.0;
    for (size_t i = 0; i < u.core_count; i++) {
        ASSERT_TRUE(u.core_pcts[i] >= 0.0 && u.core_pcts[i] <= 100.0);
        core_sum += u.core_pcts[i];
    }
    ASSERT_TRUE(u.total_pct > 0.0);
    ASSERT_TRUE(u.user_pct > 0.0);
    ASSERT_TRUE(core_sum >= 50.0);

    double core_mean = core_sum / (double)u.core_count;
    ASSERT_NEAR(u.total_pct, core_mean, 5.0);

    cpu_usage_free(&u);
    cpu_snapshot_free(&prev);
    cpu_snapshot_free(&cur);
    return 0;
}
