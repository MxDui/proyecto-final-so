#define _POSIX_C_SOURCE 200809L

#include "ui/input.h"

#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static struct termios g_orig_termios;
static bool g_raw_enabled = false;

/*
 * @brief  Calcula los milisegundos que faltan para llegar a deadline.
 * @param  deadline  instante objetivo en CLOCK_MONOTONIC.
 * @return Milisegundos restantes (>= 0).
 */
static int remaining_ms(const struct timespec *deadline) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    long sec = deadline->tv_sec - now.tv_sec;
    long nsec = deadline->tv_nsec - now.tv_nsec;
    long rem = sec * 1000L + nsec / 1000000L;
    if (rem < 0) {
        return 0;
    }
    if (rem > 60000L) {
        return 60000;
    }
    return (int)rem;
}

/*
 * @brief  Lee un byte disponible de stdin y verifica si es 'q' o 'Q'.
 * @return 1 si el usuario presionó 'q'/'Q', 0 en otro caso.
 */
static int read_quit_key(void) {
    char ch = '\0';
    ssize_t n = read(STDIN_FILENO, &ch, 1);
    return (n == 1 && (ch == 'q' || ch == 'Q')) ? 1 : 0;
}

/*
 * @brief  Activa lectura inmediata de teclas sin eco si stdin es una terminal.
 * @return No retorna valor.
 */
void input_init(void) {
    if (isatty(STDIN_FILENO) != 1) {
        return;
    }
    if (tcgetattr(STDIN_FILENO, &g_orig_termios) != 0) {
        return;
    }

    struct termios raw = g_orig_termios;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) {
        g_raw_enabled = true;
    }
}

/*
 * @brief  Restaura la configuración original de la terminal si fue modificada.
 * @return No retorna valor.
 */
void input_cleanup(void) {
    if (g_raw_enabled) {
        tcsetattr(STDIN_FILENO, TCSANOW, &g_orig_termios);
        g_raw_enabled = false;
    }
}

/*
 * @brief  Espera ms milisegundos vigilando si el usuario presiona 'q' o si se
 *         activa la bandera stop por señal.
 * @param  ms    tiempo de espera en milisegundos.
 * @param  stop  bandera de terminación modificada por señales.
 * @return 1 si se pidió salir (tecla 'q'/'Q' o *stop activo), 0 si pasó ms.
 */
int input_wait_ms(int ms, const volatile sig_atomic_t *stop) {
    if (stop && *stop) {
        return 1;
    }
    if (ms <= 0) {
        return 0;
    }

    struct timespec deadline;
    clock_gettime(CLOCK_MONOTONIC, &deadline);
    deadline.tv_sec += ms / 1000;
    deadline.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (deadline.tv_nsec >= 1000000000L) {
        deadline.tv_sec += 1;
        deadline.tv_nsec -= 1000000000L;
    }

    while (!stop || !*stop) {
        int timeout = remaining_ms(&deadline);
        if (timeout <= 0) {
            return 0;
        }

        struct pollfd pfd;
        pfd.fd = g_raw_enabled ? STDIN_FILENO : -1;
        pfd.events = POLLIN;
        pfd.revents = 0;

        int rc = poll(&pfd, 1, timeout);
        if (rc < 0) {
            if (errno == EINTR) {
                continue;
            }
            return 0;
        }
        if (rc == 0) {
            return 0;
        }
        if (pfd.revents & POLLIN) {
            if (read_quit_key()) {
                return 1;
            }
        } else if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
            g_raw_enabled = false;
        }
    }

    return 1;
}
