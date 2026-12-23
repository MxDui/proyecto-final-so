#ifndef CORE_CONFIG_H
#define CORE_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MONIGEN_VERSION "0.1.0"

#define MONIGEN_DEFAULT_INTERVAL_MS 1000
#define MONIGEN_MIN_INTERVAL_MS     100
#define MONIGEN_MAX_INTERVAL_MS     60000

typedef struct {
    int interval_ms;
    int max_samples;
    bool once_mode;
    bool plain_mode;
} Config;

#endif
