#define _POSIX_C_SOURCE 200809L

#include "test.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/*
 * @brief  Devuelve la ruta del binario a probar (MONIGEN_BIN o ./bin/monigen).
 * @return Ruta al ejecutable.
 */
static const char *monigen_bin(void) {
    const char *env = getenv("MONIGEN_BIN");
    return (env && env[0] != '\0') ? env : "./bin/monigen";
}

/*
 * @brief  Ejecuta el binario con argv, captura stdout en out y guarda el código
 *         de salida en exit_code.
 * @param  argv       argumentos terminados en NULL (argv[0] es el binario).
 * @param  out        arreglo destino para stdout (siempre termina en '\0').
 * @param  out_sz     tamaño de out en bytes.
 * @param  exit_code  código de salida del proceso hijo.
 * @return 0 si el proceso terminó normal, -1 si falló pipe/fork/waitpid.
 */
static int run_monigen_capture(char *const argv[], char *out, size_t out_sz, int *exit_code) {
    int pipefd[2];
    if (pipe(pipefd) != 0) {
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }

    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        execv(argv[0], argv);
        _exit(127);
    }

    close(pipefd[1]);
    size_t used = 0;
    while (used + 1U < out_sz) {
        ssize_t n = read(pipefd[0], out + used, out_sz - used - 1U);
        if (n <= 0) {
            break;
        }
        used += (size_t)n;
    }
    out[used] = '\0';
    close(pipefd[0]);

    int status = 0;
    if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status)) {
        return -1;
    }
    *exit_code = WEXITSTATUS(status);
    return 0;
}

/*
 * @brief  Verifica que -h muestre ayuda con salida 0 y que banderas inválidas
 *         fallen con código distinto de 0.
 * @return 0 si pasa, 1 si falla.
 */
static int test_cli_help_and_errors(void) {
    const char *bin = monigen_bin();
    char out[4096];
    int rc = -1;

    char *const help_argv[] = {(char *)bin, "-h", NULL};
    ASSERT_TRUE(run_monigen_capture(help_argv, out, sizeof(out), &rc) == 0);
    ASSERT_TRUE(rc == 0);
    ASSERT_TRUE(strstr(out, "Uso:") != NULL);
    ASSERT_TRUE(strstr(out, "-i <ms>") != NULL);

    char *const bad_min[] = {(char *)bin, "-i", "10", NULL};
    ASSERT_TRUE(run_monigen_capture(bad_min, out, sizeof(out), &rc) == 0);
    ASSERT_TRUE(rc != 0);

    char *const bad_num[] = {(char *)bin, "-i", "abc", NULL};
    ASSERT_TRUE(run_monigen_capture(bad_num, out, sizeof(out), &rc) == 0);
    ASSERT_TRUE(rc != 0);

    char *const bad_n[] = {(char *)bin, "-n", "-1", NULL};
    ASSERT_TRUE(run_monigen_capture(bad_n, out, sizeof(out), &rc) == 0);
    ASSERT_TRUE(rc != 0);

    char *const bad_opt[] = {(char *)bin, "-z", NULL};
    ASSERT_TRUE(run_monigen_capture(bad_opt, out, sizeof(out), &rc) == 0);
    ASSERT_TRUE(rc != 0);

    return 0;
}

/*
 * @brief  Ejecuta el binario en modo -1 -p y con 2 muestras (-i 150 -n 2 -p),
 *         revisando las secciones impresas y que no salgan códigos ANSI.
 * @return 0 si pasa, 1 si falla.
 */
static int test_cli_once_and_multisample(void) {
    const char *bin = monigen_bin();
    char out[16384];
    int rc = -1;

    char *const once_argv[] = {(char *)bin, "-1", "-p", NULL};
    ASSERT_TRUE(run_monigen_capture(once_argv, out, sizeof(out), &rc) == 0);
    ASSERT_TRUE(rc == 0);
    ASSERT_TRUE(strstr(out, "monigen v") != NULL);
    ASSERT_TRUE(strstr(out, "[PROCESADOR (CPU) - /proc/stat]") != NULL);
    ASSERT_TRUE(strstr(out, "[MEMORIA (RAM / SWAP) - /proc/meminfo + sysinfo()]") != NULL);
    ASSERT_TRUE(strstr(out, "Muestra #1") != NULL);
    ASSERT_TRUE(strstr(out, "\033[") == NULL);

    char *const multi_argv[] = {(char *)bin, "-i", "150", "-n", "2", "-p", NULL};
    ASSERT_TRUE(run_monigen_capture(multi_argv, out, sizeof(out), &rc) == 0);
    ASSERT_TRUE(rc == 0);
    ASSERT_TRUE(strstr(out, "Muestra #1") != NULL);
    ASSERT_TRUE(strstr(out, "Muestra #2") != NULL);
    ASSERT_TRUE(strstr(out, "Muestra #3") == NULL);
    ASSERT_TRUE(strstr(out, "\033[") == NULL);

    return 0;
}

/*
 * @brief  Corre las pruebas de integración de línea de comandos y salida.
 * @return Número de fallos (0 si todas pasan).
 */
int test_integration_cli(void) {
    int failures = 0;
    failures += test_cli_help_and_errors();
    failures += test_cli_once_and_multisample();
    return failures;
}
