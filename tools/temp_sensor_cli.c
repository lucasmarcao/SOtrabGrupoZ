#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "temp_sensor_commands.h"
#include "temp_sensor_ioctl.h"
#include "temp_sensor_types.h"

static void print_usage(const char *program)
{
    fprintf(stderr,
            "Uso: %s <comando> [argumentos]\n"
            "Comandos:\n"
            "  status                         Exibe o estado completo\n"
            "  current                        Consulta a temperatura atual\n"
            "  history                        Exibe o historico de amostras\n"
            "  interval <ms>                  Configura o intervalo (100 a 60000 ms)\n"
            "  limits <min_C> <max_C>         Configura os limites em Celsius\n"
            "  stats                          Exibe estatisticas de utilizacao\n"
            "  clear-history                  Limpa o historico\n",
            program);
}

static int open_device(int writable)
{
    int flags = writable ? O_RDWR : O_RDONLY;
    int fd = open(TEMP_SENSOR_DEVICE_PATH, flags);

    if (fd < 0) {
        int err = errno;

        fprintf(stderr, "Nao foi possivel abrir %s: %s\n",
                TEMP_SENSOR_DEVICE_PATH, strerror(err));
        if (err == ENOENT)
            fprintf(stderr, "Verifique se o modulo temp_sensor esta carregado.\n");
        else if (err == EACCES || err == EPERM)
            fprintf(stderr, "Tente executar o comando com sudo.\n");
    }
    return fd;
}

static int parse_interval(const char *text, __u32 *interval)
{
    char *end = NULL;
    unsigned long value;

    if (!text || *text == '\0' || *text == '-' || *text == '+' ||
        isspace((unsigned char)*text))
        return -1;

    errno = 0;
    value = strtoul(text, &end, 10);
    if (errno || end == text || *end != '\0' ||
        value < TEMP_SENSOR_INTERVAL_MIN_MS ||
        value > TEMP_SENSOR_INTERVAL_MAX_MS)
        return -1;

    *interval = (__u32)value;
    return 0;
}

static int parse_temperature(const char *text, __s32 *temperature_mc)
{
    char *end = NULL;
    double value;
    double scaled;
    long long rounded;

    if (!text || *text == '\0' || isspace((unsigned char)*text))
        return -1;

    errno = 0;
    value = strtod(text, &end);
    if (errno || end == text || *end != '\0' || !isfinite(value))
        return -1;

    scaled = value * 1000.0;
    if (scaled < (double)TEMP_SENSOR_VALID_MIN_MC - 0.5 ||
        scaled > (double)TEMP_SENSOR_VALID_MAX_MC + 0.5)
        return -1;

    rounded = (scaled >= 0.0) ? (long long)(scaled + 0.5)
                              : (long long)(scaled - 0.5);
    if (rounded < TEMP_SENSOR_VALID_MIN_MC || rounded > TEMP_SENSOR_VALID_MAX_MC)
        return -1;

    *temperature_mc = (__s32)rounded;
    return 0;
}

static void print_temperature(__s32 temperature_mc)
{
    printf("%.3f C", (double)temperature_mc / 1000.0);
}

static int command_status(int fd)
{
    struct temp_sensor_status status;

    if (ioctl(fd, TEMP_SENSOR_IOC_GET_STATUS, &status) < 0) {
        perror("ioctl GET_STATUS");
        return 1;
    }

    printf("Temperatura atual: ");
    print_temperature(status.current_sample.temperature_mc);
    printf("\nSequencia: %u\nIntervalo: %u ms\nLimites: ",
           status.current_sample.sequence, status.interval_ms);
    print_temperature(status.limits.min_mc);
    printf(" ate ");
    print_temperature(status.limits.max_mc);
    printf("\nHistorico: %u/%u amostras\nAlerta: %s\nSensor: %s\n",
           status.history_count, TEMP_SENSOR_HISTORY_SIZE,
           status.alert_active ? "ATIVO" : "inativo",
           status.running ? "em execucao" : "parado");
    return 0;
}

static int command_current(int fd)
{
    struct temp_sensor_sample sample;

    if (ioctl(fd, TEMP_SENSOR_IOC_GET_CURRENT, &sample) < 0) {
        perror("ioctl GET_CURRENT");
        return 1;
    }

    printf("Temperatura atual: ");
    print_temperature(sample.temperature_mc);
    printf(" | sequencia=%u | tempo_monotonico=%.3f s\n",
           sample.sequence, (double)sample.timestamp_ns / 1000000000.0);
    return 0;
}

static int command_history(int fd)
{
    struct temp_sensor_history history;
    __u32 i;

    if (ioctl(fd, TEMP_SENSOR_IOC_GET_HISTORY, &history) < 0) {
        perror("ioctl GET_HISTORY");
        return 1;
    }

    if (history.count > TEMP_SENSOR_HISTORY_SIZE) {
        fprintf(stderr, "Resposta invalida do driver: history.count=%u excede %u.\n",
                history.count, TEMP_SENSOR_HISTORY_SIZE);
        return 1;
    }

    if (history.count == 0) {
        puts("Historico vazio.");
        return 0;
    }

    printf("Historico: %u amostra(s), da mais antiga para a mais recente\n",
           history.count);
    for (i = 0; i < history.count; i++) {
        printf("[%02u] seq=%u temperatura=", i,
               history.samples[i].sequence);
        print_temperature(history.samples[i].temperature_mc);
        printf(" tempo_monotonico=%.3f s\n",
               (double)history.samples[i].timestamp_ns / 1000000000.0);
    }
    return 0;
}

static int command_stats(int fd)
{
    struct temp_sensor_stats stats;

    if (ioctl(fd, TEMP_SENSOR_IOC_GET_STATS, &stats) < 0) {
        perror("ioctl GET_STATS");
        return 1;
    }

    printf("Aberturas:       %llu\n", (unsigned long long)stats.opens);
    printf("Fechamentos:     %llu\n", (unsigned long long)stats.releases);
    printf("Leituras:        %llu\n", (unsigned long long)stats.reads);
    printf("Escritas:        %llu\n", (unsigned long long)stats.writes);
    printf("IOCTLs:          %llu\n", (unsigned long long)stats.ioctls);
    printf("Amostras:        %llu\n", (unsigned long long)stats.samples);
    printf("Alertas:         %llu\n", (unsigned long long)stats.alerts);
    return 0;
}

int main(int argc, char **argv)
{
    struct temp_sensor_interval interval;
    struct temp_sensor_limits limits;
    int fd;
    int result = 1;
    int requires_write = 0;

    if (argc < 2) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_usage(argv[0]);
        return EXIT_SUCCESS;
    }

    if ((strcmp(argv[1], "status") == 0 ||
         strcmp(argv[1], "current") == 0 ||
         strcmp(argv[1], "history") == 0 ||
         strcmp(argv[1], "stats") == 0) && argc == 2) {
        requires_write = 0;
    } else if (strcmp(argv[1], "clear-history") == 0 && argc == 2) {
        requires_write = 1;
    } else if (strcmp(argv[1], "interval") == 0 && argc == 3) {
        if (parse_interval(argv[2], &interval.interval_ms) < 0) {
            fprintf(stderr, "Intervalo invalido. Use um inteiro entre %u e %u ms.\n",
                    TEMP_SENSOR_INTERVAL_MIN_MS, TEMP_SENSOR_INTERVAL_MAX_MS);
            return EXIT_FAILURE;
        }
        requires_write = 1;
    } else if (strcmp(argv[1], "limits") == 0 && argc == 4) {
        if (parse_temperature(argv[2], &limits.min_mc) < 0 ||
            parse_temperature(argv[3], &limits.max_mc) < 0) {
            fprintf(stderr,
                    "Temperatura invalida. Informe valores entre %.1f C e %.1f C.\n",
                    (double)TEMP_SENSOR_VALID_MIN_MC / 1000.0,
                    (double)TEMP_SENSOR_VALID_MAX_MC / 1000.0);
            return EXIT_FAILURE;
        }
        if (limits.min_mc >= limits.max_mc) {
            fprintf(stderr, "Limites invalidos. Informe min_C menor que max_C.\n");
            return EXIT_FAILURE;
        }
        requires_write = 1;
    } else {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    fd = open_device(requires_write);
    if (fd < 0)
        return EXIT_FAILURE;

    if (strcmp(argv[1], "status") == 0) {
        result = command_status(fd);
    } else if (strcmp(argv[1], "current") == 0) {
        result = command_current(fd);
    } else if (strcmp(argv[1], "history") == 0) {
        result = command_history(fd);
    } else if (strcmp(argv[1], "stats") == 0) {
        result = command_stats(fd);
    } else if (strcmp(argv[1], "clear-history") == 0) {
        if (ioctl(fd, TEMP_SENSOR_IOC_CLEAR_HISTORY) < 0)
            perror("ioctl CLEAR_HISTORY");
        else {
            puts("Historico limpo.");
            result = 0;
        }
    } else if (strcmp(argv[1], "interval") == 0) {
        if (ioctl(fd, TEMP_SENSOR_IOC_SET_INTERVAL, &interval) < 0) {
            perror("ioctl SET_INTERVAL");
        } else {
            printf("Intervalo configurado para %u ms.\n", interval.interval_ms);
            result = 0;
        }
    } else if (strcmp(argv[1], "limits") == 0) {
        if (ioctl(fd, TEMP_SENSOR_IOC_SET_LIMITS, &limits) < 0) {
            perror("ioctl SET_LIMITS");
        } else {
            printf("Limites configurados: ");
            print_temperature(limits.min_mc);
            printf(" ate ");
            print_temperature(limits.max_mc);
            putchar('\n');
            result = 0;
        }
    }

    if (close(fd) < 0) {
        perror("close");
        result = 1;
    }
    return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
