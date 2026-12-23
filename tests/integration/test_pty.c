#define _XOPEN_SOURCE 700
#define _DEFAULT_SOURCE

#include "test.h"

#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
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
 * @brief  Abre un par de pseudo-terminal (master y slave) con POSIX PTY.
 * @param  master_fd  descriptor del extremo master.
 * @param  slave_fd   descriptor del extremo slave.
 * @return 0 si todo bien, -1 si falla.
 */
static int open_pty_pair(int *master_fd, int *slave_fd) {
    int mfd = posix_openpt(O_RDWR | O_NOCTTY);
    if (mfd < 0) {
        return -1;
    }
    if (grantpt(mfd) != 0 || unlockpt(mfd) != 0) {
        close(mfd);
        return -1;
    }

    const char *name = ptsname(mfd);
    if (!name) {
        close(mfd);
        return -1;
    }

    int sfd = open(name, O_RDWR | O_NOCTTY);
    if (sfd < 0) {
        close(mfd);
        return -1;
    }

    *master_fd = mfd;
    *slave_fd = sfd;
    return 0;
}

/*
 * @brief  Lanza el binario conectado al slave del PTY como terminal de control.
 * @param  master_fd  extremo master (se cierra en el hijo).
 * @param  slave_fd   extremo slave asignado a stdin, stdout y stderr.
 * @return PID del hijo, o -1 si falla fork().
 */
static pid_t spawn_on_pty(int master_fd, int slave_fd) {
    const char *bin = monigen_bin();
    pid_t pid = fork();
    if (pid != 0) {
        return pid;
    }

    setsid();
    (void)ioctl(slave_fd, TIOCSCTTY, 0);
    dup2(slave_fd, STDIN_FILENO);
    dup2(slave_fd, STDOUT_FILENO);
    dup2(slave_fd, STDERR_FILENO);
    close(master_fd);
    close(slave_fd);

    char *const argv[] = {(char *)bin, "-i", "5000", NULL};
    execv(bin, argv);
    _exit(127);
}

/*
 * @brief  Espera hasta timeout_ms a que el hijo termine y guarda su código.
 * @param  pid         PID del proceso hijo.
 * @param  timeout_ms  tiempo máximo de espera en milisegundos.
 * @param  exit_code   código de salida en caso de terminación normal.
 * @return 0 si terminó a tiempo, -1 si expiró el tiempo o falló.
 */
static int wait_child_ms(pid_t pid, int timeout_ms, int *exit_code) {
    struct timespec nap = {0, 10000000L};
    int elapsed = 0;

    while (elapsed < timeout_ms) {
        int status = 0;
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            if (!WIFEXITED(status)) {
                return -1;
            }
            *exit_code = WEXITSTATUS(status);
            return 0;
        }
        if (r < 0) {
            return -1;
        }
        nanosleep(&nap, NULL);
        elapsed += 10;
    }

    kill(pid, SIGKILL);
    waitpid(pid, NULL, 0);
    return -1;
}

/*
 * @brief  Inicia monigen en un PTY, dispara la salida (tecla o señal) y
 *         comprueba que cierre rápido con código 0 y restaure termios.
 * @param  key    byte a escribir en el PTY, o '\0' para enviar sig.
 * @param  sig    señal a enviar si key == '\0'.
 * @return 0 si pasa, 1 si falla.
 */
static int verify_pty_exit(char key, int sig) {
    int master_fd = -1;
    int slave_fd = -1;
    ASSERT_TRUE(open_pty_pair(&master_fd, &slave_fd) == 0);

    struct termios before;
    ASSERT_TRUE(tcgetattr(slave_fd, &before) == 0);

    pid_t pid = spawn_on_pty(master_fd, slave_fd);
    ASSERT_TRUE(pid > 0);

    struct timespec init_nap = {0, 150000000L};
    nanosleep(&init_nap, NULL);

    if (key != '\0') {
        ASSERT_TRUE(write(master_fd, &key, 1) == 1);
    } else {
        ASSERT_TRUE(kill(pid, sig) == 0);
    }

    int rc = -1;
    int waited = wait_child_ms(pid, 1500, &rc);

    struct termios after;
    int got_after = tcgetattr(slave_fd, &after);
    close(master_fd);
    close(slave_fd);

    ASSERT_TRUE(waited == 0);
    ASSERT_TRUE(rc == 0);
    ASSERT_TRUE(got_after == 0);
    ASSERT_TRUE(before.c_lflag == after.c_lflag);
    return 0;
}

/*
 * @brief  Corre las pruebas de integración en terminal interactiva (q, Q,
 *         Ctrl+C y SIGTERM).
 * @return Número de fallos (0 si todas pasan).
 */
int test_integration_pty(void) {
    int failures = 0;
    failures += verify_pty_exit('q', 0);
    failures += verify_pty_exit('Q', 0);
    failures += verify_pty_exit('\x03', 0);
    failures += verify_pty_exit('\0', SIGTERM);
    return failures;
}
