#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "temp_sensor_commands.h"
#include "temp_sensor_ioctl.h"
#include "temp_sensor_types.h"

static int failures;

#define CHECK(condition, description) do { \
    if (condition) { \
        printf("[OK] %s\n", description); \
    } else { \
        printf("[FALHOU] %s\n", description); \
        failures++; \
    } \
} while (0)

int main(void)
{
    int fd;
    struct temp_sensor_sample current;
    struct temp_sensor_history history;
    struct temp_sensor_interval interval;
    struct temp_sensor_limits limits;
    struct temp_sensor_stats stats;
    char command[] = "interval_ms=500\n";
    char read_buffer[512];
    ssize_t bytes_read;

    fd = open(TEMP_SENSOR_DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "Nao foi possivel abrir %s: %s\n",
                TEMP_SENSOR_DEVICE_PATH, strerror(errno));
        return EXIT_FAILURE;
    }

    bytes_read = read(fd, read_buffer, sizeof(read_buffer) - 1);
    if (bytes_read > 0)
        read_buffer[bytes_read] = '\0';
    CHECK(bytes_read > 0 && strstr(read_buffer, "current_mc=") != NULL,
          "leitura textual do dispositivo pela operacao read");

    CHECK(ioctl(fd, TEMP_SENSOR_IOC_GET_CURRENT, &current) == 0,
          "consulta da temperatura atual via ioctl");
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_GET_HISTORY, &history) == 0 &&
          history.count <= TEMP_SENSOR_HISTORY_SIZE,
          "consulta do historico circular");

    interval.interval_ms = 250;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_INTERVAL, &interval) == 0,
          "configuracao de intervalo valido");

    interval.interval_ms = 10;
    errno = 0;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_INTERVAL, &interval) == -1 &&
          errno == EINVAL,
          "rejeicao de intervalo abaixo do minimo");

    limits.min_mc = 10000;
    limits.max_mc = 42000;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits) == 0,
          "configuracao de limites validos");

    limits.min_mc = 50000;
    limits.max_mc = 20000;
    errno = 0;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits) == -1 &&
          errno == EINVAL,
          "rejeicao de limites invertidos");

    CHECK(write(fd, command, sizeof(command) - 1) ==
          (ssize_t)(sizeof(command) - 1),
          "configuracao textual pela operacao write");

    CHECK(ioctl(fd, TEMP_SENSOR_IOC_GET_STATS, &stats) == 0 &&
          stats.samples >= 1,
          "consulta das estatisticas de utilizacao");

    CHECK(ioctl(fd, TEMP_SENSOR_IOC_CLEAR_HISTORY) == 0,
          "limpeza do historico");
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_GET_HISTORY, &history) == 0 &&
          history.count == 0,
          "historico vazio apos limpeza");

    /* Restaura uma configuracao padrao para nao deixar o sensor alterado. */
    interval.interval_ms = TEMP_SENSOR_DEFAULT_INTERVAL;
    (void)ioctl(fd, TEMP_SENSOR_IOC_SET_INTERVAL, &interval);
    limits.min_mc = TEMP_SENSOR_DEFAULT_MIN_MC;
    limits.max_mc = TEMP_SENSOR_DEFAULT_MAX_MC;
    (void)ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits);

    if (close(fd) < 0) {
        perror("close");
        failures++;
    }

    printf("\nResultado: %d falha(s).\n", failures);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
