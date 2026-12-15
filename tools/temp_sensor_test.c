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
    int ro_fd;
    struct temp_sensor_sample current;
    struct temp_sensor_history history;
    struct temp_sensor_interval interval;
    struct temp_sensor_limits limits;
    struct temp_sensor_limits read_limits;
    struct temp_sensor_stats stats;
    struct temp_sensor_status status;
    char command[] = "interval_ms=500\n";
    char invalid_cmd[] = "chave_invalida=123\n";
    char empty_cmd[] = "   \n";
    char bad_value_cmd[] = "interval_ms=abc\n";
    char embedded_nul[] = "interval_ms=500\0extra";
    char oversized_cmd[140];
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
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_GET_STATUS, &status) == 0 &&
          status.running == 1U,
          "consulta do estado completo via ioctl GET_STATUS");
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

    interval.interval_ms = TEMP_SENSOR_INTERVAL_MAX_MS + 1U;
    errno = 0;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_INTERVAL, &interval) == -1 &&
          errno == EINVAL,
          "rejeicao de intervalo acima do maximo");

    limits.min_mc = 10000;
    limits.max_mc = 42000;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits) == 0,
          "configuracao de limites validos");

    CHECK(ioctl(fd, TEMP_SENSOR_IOC_GET_LIMITS, &read_limits) == 0 &&
          read_limits.min_mc == 10000 && read_limits.max_mc == 42000,
          "consulta dos limites configurados via ioctl GET_LIMITS");

    limits.min_mc = 50000;
    limits.max_mc = 20000;
    errno = 0;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits) == -1 &&
          errno == EINVAL,
          "rejeicao de limites invertidos");

    limits.min_mc = 25000;
    limits.max_mc = 25000;
    errno = 0;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits) == -1 &&
          errno == EINVAL,
          "rejeicao de limites iguais");

    limits.min_mc = TEMP_SENSOR_VALID_MIN_MC - 1;
    limits.max_mc = 30000;
    errno = 0;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits) == -1 &&
          errno == EINVAL,
          "rejeicao de limite minimo abaixo da faixa permitida");

    limits.min_mc = 20000;
    limits.max_mc = TEMP_SENSOR_VALID_MAX_MC + 1;
    errno = 0;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits) == -1 &&
          errno == EINVAL,
          "rejeicao de limite maximo acima da faixa permitida");

    errno = 0;
    CHECK(ioctl(fd, _IO('X', 0x99)) == -1 && errno == ENOTTY,
          "rejeicao de comando ioctl desconhecido (ENOTTY)");

    errno = 0;
    CHECK(ioctl(fd, TEMP_SENSOR_IOC_GET_CURRENT, NULL) == -1 &&
          errno == EFAULT,
          "rejeicao de ponteiro nulo no ioctl (EFAULT)");

    ro_fd = open(TEMP_SENSOR_DEVICE_PATH, O_RDONLY);
    CHECK(ro_fd >= 0, "abertura do dispositivo em modo somente leitura");
    if (ro_fd >= 0) {
        interval.interval_ms = 500;
        errno = 0;
        CHECK(ioctl(ro_fd, TEMP_SENSOR_IOC_SET_INTERVAL, &interval) == -1 &&
              errno == EACCES,
              "bloqueio de SET_INTERVAL em descritor somente leitura (EACCES)");

        errno = 0;
        CHECK(ioctl(ro_fd, TEMP_SENSOR_IOC_CLEAR_HISTORY) == -1 &&
              errno == EACCES,
              "bloqueio de CLEAR_HISTORY em descritor somente leitura (EACCES)");

        if (close(ro_fd) < 0) {
            perror("close ro_fd");
            failures++;
        }
    }

    CHECK(write(fd, command, sizeof(command) - 1) ==
          (ssize_t)(sizeof(command) - 1),
          "configuracao textual pela operacao write");

    errno = 0;
    CHECK(write(fd, invalid_cmd, sizeof(invalid_cmd) - 1) == -1 &&
          errno == EINVAL,
          "rejeicao de comando textual desconhecido (EINVAL)");

    errno = 0;
    CHECK(write(fd, empty_cmd, sizeof(empty_cmd) - 1) == -1 &&
          errno == EINVAL,
          "rejeicao de comando textual vazio (EINVAL)");

    errno = 0;
    CHECK(write(fd, bad_value_cmd, sizeof(bad_value_cmd) - 1) == -1 &&
          errno == EINVAL,
          "rejeicao de valor nao numerico em write (EINVAL)");

    errno = 0;
    CHECK(write(fd, embedded_nul, sizeof(embedded_nul) - 1) == -1 &&
          errno == EINVAL,
          "rejeicao de byte NUL embutido em write (EINVAL)");

    memset(oversized_cmd, 'a', sizeof(oversized_cmd));
    errno = 0;
    CHECK(write(fd, oversized_cmd, sizeof(oversized_cmd)) == -1 &&
          errno == E2BIG,
          "rejeicao de escrita acima do limite de 128 bytes (E2BIG)");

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
