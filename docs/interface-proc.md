# Interfaces textuais `/proc` e `/dev`

## 1. Visão geral

O driver disponibiliza duas interfaces capazes de apresentar o estado do sensor em texto:

- `/proc/temp_sensor`: interface criada por `proc_create()` com permissões declaradas como `0644`.
- `/dev/temp_sensor`: dispositivo de caractere que implementa `read()` e `write()`, além dos comandos `ioctl`.

As duas interfaces textuais usam a mesma rotina central para formatar o estado e interpretar comandos de configuração.

## 2. Leitura do estado

Com o módulo carregado:

```bash
cat /proc/temp_sensor
```

A saída segue este formato:

```text
current_mc=25000
sequence=12
interval_ms=1000
min_mc=18000
max_mc=35000
alert_active=0
running=1
history_count=12
stats.opens=1
stats.releases=0
stats.reads=0
stats.writes=0
stats.ioctls=0
stats.samples=12
stats.alerts=2
```

Os números acima são apenas ilustrativos. Os campos significam:

| Campo | Significado |
|---|---|
| `current_mc` | Temperatura atual em milésimos de grau Celsius. |
| `sequence` | Número sequencial da amostra atual. |
| `interval_ms` | Intervalo de coleta configurado, em milissegundos. |
| `min_mc` | Limite mínimo configurado, em m°C. |
| `max_mc` | Limite máximo configurado, em m°C. |
| `alert_active` | `1` se a amostra atual estiver fora dos limites; caso contrário, `0`. |
| `running` | `1` enquanto o sensor estiver em execução; caso contrário, `0`. |
| `history_count` | Quantidade de amostras armazenadas no histórico. |
| `stats.*` | Contadores de utilização do dispositivo. |

O formato numérico sem separador decimal é intencional. Para converter `current_mc` em °C, divida o valor por 1.000.

A leitura também está disponível em `/dev/temp_sensor`:

```bash
sudo cat /dev/temp_sensor
```

A operação `read()` usa a posição do arquivo (`loff_t`) para permitir leituras parciais e indicar fim do conteúdo após a leitura completa.

## 3. Escrita de comandos

A escrita em `/proc/temp_sensor` e em `/dev/temp_sensor` aceita um comando textual por chamada. O comando deve ter menos de 128 bytes e terminar opcionalmente com quebra de linha.

A rotina remove espaços e quebras de linha nas extremidades, interpreta a chave e valida o valor.

### 3.1 Configurar o intervalo

Formato:

```text
interval_ms=VALOR
```

Exemplo para 500 ms:

```bash
printf 'interval_ms=500\n' | sudo tee /proc/temp_sensor
```

Valores permitidos: 100 a 60.000 ms.

### 3.2 Configurar os dois limites

Formato:

```text
limits=MINIMO,MAXIMO
```

Os valores são expressos em milésimos de grau Celsius, e não em graus Celsius.

Exemplo para mínimo de 18 °C e máximo de 32 °C:

```bash
printf 'limits=18000,32000\n' | sudo tee /proc/temp_sensor
```

É necessário que o mínimo seja inferior ao máximo. A faixa de limites configurável é de -40.000 a 125.000 m°C.

### 3.3 Alterar somente o limite mínimo

Formato:

```text
min_mc=VALOR
```

Exemplo:

```bash
printf 'min_mc=20000\n' | sudo tee /proc/temp_sensor
```

O valor deve respeitar a faixa configurável e continuar abaixo do limite máximo já definido.

### 3.4 Alterar somente o limite máximo

Formato:

```text
max_mc=VALOR
```

Exemplo:

```bash
printf 'max_mc=33000\n' | sudo tee /proc/temp_sensor
```

O valor deve respeitar a faixa configurável e continuar acima do limite mínimo já definido.

## 4. Exemplo completo

```bash
# Consultar o estado
cat /proc/temp_sensor

# Coletar a cada meio segundo
printf 'interval_ms=500\n' | sudo tee /proc/temp_sensor

# Configurar limites de 18 °C a 32 °C
printf 'limits=18000,32000\n' | sudo tee /proc/temp_sensor

# Consultar novamente
cat /proc/temp_sensor
```

## 5. Formato de escrita pelo dispositivo `/dev`

A mesma sintaxe pode ser enviada ao dispositivo de caractere. Por exemplo:

```bash
printf 'interval_ms=500\n' | sudo tee /dev/temp_sensor
printf 'limits=18000,32000\n' | sudo tee /dev/temp_sensor
```

A aplicação `temp_sensor_test` usa a operação `write()` para validar a configuração textual. A CLI principal prefere `ioctl` para configurar intervalo e limites.

## 6. Validação e erros

- Comando vazio, chave desconhecida, valor não numérico ou byte NUL (`\0`) embutido: `EINVAL`.
- Intervalo fora do intervalo permitido: `EINVAL`.
- Limites fora da faixa ou mínimo maior/igual ao máximo: `EINVAL`.
- Offset negativo na leitura: `EINVAL`.
- Escrita com 128 bytes ou mais: `E2BIG`.
- Ponteiro nulo ou falha ao copiar dados do usuário: `EFAULT`.
- Sensor parado durante operação de configuração: `ENODEV`.
- Buffer interno insuficiente para formatar o estado: `ENOSPC`.
- Espera pelo mutex interrompida por sinal: `ERESTARTSYS` (exposto como `EINTR` quando não reiniciado).

A rotina de escrita retorna a quantidade de bytes consumida quando o comando é aceito. Em caso de erro, retorna o código negativo correspondente, que aparece como `-1` e `errno` na aplicação de usuário.

## 7. Observações

1. A interface `/proc` é global: existe uma entrada `/proc/temp_sensor` para a instância única deste módulo.
2. Os contadores `reads` e `writes` são compartilhados entre as operações de `/dev` e `/proc`.
3. Os contadores `opens` e `releases` são incrementados pelas operações do dispositivo de caractere; o código de `/proc` não registra abertura/fechamento.
4. O histórico não é impresso na leitura textual; para obtê-lo, use `TEMP_SENSOR_IOC_GET_HISTORY` ou a CLI `history`.
5. As interfaces são removidas quando o módulo é descarregado.
