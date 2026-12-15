# Interface `ioctl` do Sensor Virtual de Temperatura

## 1. Objetivo

A interface `ioctl` permite que uma aplicação envie operações de controle ao driver de caractere sem precisar interpretar comandos textuais. Os códigos e as estruturas são definidos em:

- `include/temp_sensor_ioctl.h`;
- `include/temp_sensor_types.h`.

A aplicação deve abrir `/dev/temp_sensor` antes de chamar `ioctl()`.

## 2. Identificador dos comandos

Todos os comandos usam o identificador mágico `'T'`, definido por `TEMP_SENSOR_IOC_MAGIC`. Os números de operação ocupam os códigos `0x01` a `0x08`.

| Macro | Direção | Número | Argumento |
|---|---|---:|---|
| `TEMP_SENSOR_IOC_GET_CURRENT` | Kernel → usuário (`_IOR`) | `0x01` | `struct temp_sensor_sample` |
| `TEMP_SENSOR_IOC_GET_HISTORY` | Kernel → usuário (`_IOR`) | `0x02` | `struct temp_sensor_history` |
| `TEMP_SENSOR_IOC_SET_INTERVAL` | Usuário → kernel (`_IOW`) | `0x03` | `struct temp_sensor_interval` |
| `TEMP_SENSOR_IOC_SET_LIMITS` | Usuário → kernel (`_IOW`) | `0x04` | `struct temp_sensor_limits` |
| `TEMP_SENSOR_IOC_GET_LIMITS` | Kernel → usuário (`_IOR`) | `0x05` | `struct temp_sensor_limits` |
| `TEMP_SENSOR_IOC_GET_STATS` | Kernel → usuário (`_IOR`) | `0x06` | `struct temp_sensor_stats` |
| `TEMP_SENSOR_IOC_CLEAR_HISTORY` | Sem argumento (`_IO`) | `0x07` | Nenhum |
| `TEMP_SENSOR_IOC_GET_STATUS` | Kernel → usuário (`_IOR`) | `0x08` | `struct temp_sensor_status` |

`_IOR`, `_IOW` e `_IO` codificam a direção e o tipo/tamanho esperado do argumento. Esses códigos são declarados no header compartilhado, evitando que a aplicação e o módulo usem números independentes.

## 3. Estruturas de dados

Todos os campos de temperatura usam milésimos de grau Celsius (`m°C`). Exemplos:

- `18000` representa `18,000 °C`;
- `25375` representa `25,375 °C`;
- `-5000` representa `-5,000 °C`.

### 3.1 `struct temp_sensor_sample`

| Campo | Tipo | Significado |
|---|---|---|
| `timestamp_ns` | `__u64` | Timestamp monotônico em nanossegundos, obtido por `ktime_get_ns()`. |
| `temperature_mc` | `__s32` | Temperatura em milésimos de grau Celsius. |
| `sequence` | `__u32` | Número sequencial da amostra. |

### 3.2 `struct temp_sensor_interval`

| Campo | Tipo | Significado |
|---|---|---|
| `interval_ms` | `__u32` | Intervalo de coleta em milissegundos. |

O intervalo aceito vai de 100 a 60.000 ms.

### 3.3 `struct temp_sensor_limits`

| Campo | Tipo | Significado |
|---|---|---|
| `min_mc` | `__s32` | Limite mínimo em milésimos de grau Celsius. |
| `max_mc` | `__s32` | Limite máximo em milésimos de grau Celsius. |

Os limites precisam estar na faixa de -40.000 a 125.000 m°C e o mínimo precisa ser menor que o máximo.

### 3.4 `struct temp_sensor_history`

| Campo | Tipo | Significado |
|---|---|---|
| `count` | `__u32` | Quantidade de amostras válidas. |
| `samples` | Vetor de 32 `temp_sensor_sample` | Amostras, da mais antiga para a mais recente. |

### 3.5 `struct temp_sensor_stats`

| Campo | Significado |
|---|---|
| `opens` | Chamadas bem-sucedidas de `open` no dispositivo de caractere. |
| `releases` | Chamadas de `release` no dispositivo de caractere. |
| `reads` | Leituras contabilizadas pelas interfaces `/dev` e `/proc`. |
| `writes` | Escritas contabilizadas pelas interfaces `/dev` e `/proc`. |
| `ioctls` | Chamadas recebidas pelo despachante `ioctl`. |
| `samples` | Amostras geradas pelo sensor, incluindo a amostra inicial. |
| `alerts` | Amostras cuja temperatura ficou fora dos limites. |

A chamada `GET_STATS` também é contabilizada como uma chamada `ioctl`, pois o contador é incrementado antes do despacho do comando.

### 3.6 `struct temp_sensor_status`

Contém a amostra atual, os limites, o intervalo de coleta, a quantidade de amostras no histórico, o indicador de alerta e o indicador de execução do sensor.

## 4. Descrição dos comandos

### `TEMP_SENSOR_IOC_GET_CURRENT`

Recebe um ponteiro para `struct temp_sensor_sample` e copia a amostra atual para o espaço de usuário.

### `TEMP_SENSOR_IOC_GET_HISTORY`

Recebe um ponteiro para `struct temp_sensor_history` e copia as amostras válidas. A ordem apresentada é cronológica, da mais antiga para a mais recente.

### `TEMP_SENSOR_IOC_SET_INTERVAL`

Recebe `struct temp_sensor_interval`. O valor precisa estar entre 100 e 60.000 ms. Quando aceito, o trabalho periódico é reagendado com o novo intervalo.

### `TEMP_SENSOR_IOC_SET_LIMITS`

Recebe `struct temp_sensor_limits`. O mínimo deve ser inferior ao máximo e os limites devem respeitar a faixa configurável de -40 °C a 125 °C.

### `TEMP_SENSOR_IOC_GET_LIMITS`

Copia os limites mínimo e máximo atuais para a estrutura fornecida pela aplicação.

### `TEMP_SENSOR_IOC_GET_STATS`

Copia os contadores de utilização para `struct temp_sensor_stats`.

### `TEMP_SENSOR_IOC_CLEAR_HISTORY`

Não recebe ponteiro de argumento. Zera o vetor de histórico e seus índices/contador. Não altera a temperatura atual nem os contadores de estatística.

### `TEMP_SENSOR_IOC_GET_STATUS`

Copia uma fotografia do estado principal do sensor para `struct temp_sensor_status`.

## 5. Exemplo de utilização em C

Trecho ilustrativo de uma aplicação em espaço de usuário:

```c
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "temp_sensor_ioctl.h"
#include "temp_sensor_types.h"

int main(void)
{
    int fd = open("/dev/temp_sensor", O_RDONLY);
    struct temp_sensor_sample sample;

    if (fd < 0) {
        perror("open");
        return 1;
    }

    if (ioctl(fd, TEMP_SENSOR_IOC_GET_CURRENT, &sample) < 0) {
        perror("TEMP_SENSOR_IOC_GET_CURRENT");
        close(fd);
        return 1;
    }

    printf("Temperatura: %.3f C\n",
           (double)sample.temperature_mc / 1000.0);
    close(fd);
    return 0;
}
```

O exemplo pressupõe que os headers do projeto estejam no caminho de inclusão e que o módulo esteja carregado.

## 6. Erros possíveis

| Código | Situação típica |
|---|---|
| `EACCES` | Tentativa de executar operação de escrita (`SET_INTERVAL`, `SET_LIMITS`, `CLEAR_HISTORY`) em descritor aberto sem permissão de escrita (`O_RDONLY`). |
| `EFAULT` | O ponteiro do argumento é nulo ou não permite copiar dados entre usuário e kernel. |
| `EINVAL` | Intervalo ou limites inválidos. |
| `ENODEV` | O estado interno não está disponível ou o sensor não está em execução. |
| `ENOTTY` | Código `ioctl` ou identificador mágico não reconhecido pelo driver. |
| `ERESTARTSYS` / `EINTR` | A espera pelo mutex interno foi interrompida por um sinal do sistema. |

Em espaço de usuário, `ioctl()` retorna `-1` em caso de erro e define `errno` com o código correspondente.

## 7. Teste pela CLI

A CLI usa os comandos `ioctl` para as operações disponíveis:

```bash
sudo ./build/tools/temp_sensor_cli current
sudo ./build/tools/temp_sensor_cli history
sudo ./build/tools/temp_sensor_cli status
sudo ./build/tools/temp_sensor_cli interval 500
sudo ./build/tools/temp_sensor_cli limits 18 32
sudo ./build/tools/temp_sensor_cli stats
sudo ./build/tools/temp_sensor_cli clear-history
```

A CLI apresenta `limits` como graus Celsius decimais e converte os valores para milésimos de grau antes de chamar o kernel.
