# Arquitetura do Sensor Virtual de Temperatura

## 1. Visão geral

O projeto implementa um **driver de caractere** na forma de módulo carregável do kernel Linux. O dispositivo é virtual: não há comunicação com hardware físico. O próprio módulo gera valores pseudoaleatórios e disponibiliza operações para processos em espaço de usuário.

O driver oferece duas interfaces:

- `/dev/temp_sensor`: interface de dispositivo de caractere, usada pela CLI e pelo programa de testes. Implementa `open`, `release`, `read`, `write` e `unlocked_ioctl`.
- `/proc/temp_sensor`: interface textual para consultar o estado e alterar parâmetros.

A separação segue o modelo de driver Linux descrito no material SysPlay: o driver faz a ponte entre as chamadas de sistema feitas no espaço de usuário e a implementação que controla o dispositivo no kernel.

## 2. Componentes e responsabilidades

| Arquivo | Responsabilidade |
|---|---|
| `src/main.c` | Entrada e saída do módulo; registro do número de dispositivo, `cdev`, classe, dispositivo e entrada `/proc`. |
| `src/temp_sensor_core.c` | Estado central do sensor, coleta periódica, geração de valores, histórico, limites e alertas. |
| `src/temp_sensor_fops.c` | Implementação de `open`, `release`, `read` e `write` para `/dev/temp_sensor`. |
| `src/temp_sensor_ioctl.c` | Despacho e implementação dos comandos `ioctl`. |
| `src/temp_sensor_proc.c` | Operações de leitura e escrita de `/proc/temp_sensor`. |
| `src/temp_sensor_stats.c` | Incremento e consulta dos contadores de utilização. |
| `include/temp_sensor_commands.h` | Nomes, limites e parâmetros constantes do dispositivo. |
| `include/temp_sensor_internal.h` | Estrutura interna do dispositivo e protótipos usados no kernel. |
| `include/temp_sensor_ioctl.h` | Números e direções dos comandos `ioctl`. |
| `include/temp_sensor_types.h` | Estruturas compartilhadas entre kernel e aplicações. |
| `tools/temp_sensor_cli.c` | CLI para consultar e configurar o dispositivo. |
| `tools/temp_sensor_test.c` | Testes automatizados básicos da interface. |

## 3. Inicialização do módulo

A função `temp_sensor_init()` em `src/main.c`, registrada por `module_init()`, realiza as etapas:

1. Inicializa o estado interno e o trabalho periódico chamando `temp_sensor_core_init()`.
2. Reserva dinamicamente um número major/minor com `alloc_chrdev_region()`.
3. Inicializa e registra o objeto `cdev` com `cdev_init()` e `cdev_add()`.
4. Cria a classe com `class_create()`.
5. Cria o dispositivo com `device_create()`, associado ao nome `temp_sensor`.
6. Cria `/proc/temp_sensor` com `proc_create()`.
7. Registra mensagens informativas no log do kernel.

A criação do dispositivo permite que o mecanismo de dispositivos do sistema disponibilize `/dev/temp_sensor`. Em um Debian com `udev`/`devtmpfs`, o nó é administrado pelo próprio sistema; não se deve criá-lo manualmente como procedimento normal.

Se uma etapa falhar, os rótulos de erro liberam os recursos das etapas anteriores. Isso evita deixar o número de dispositivo, `cdev`, classe ou dispositivo registrados após uma inicialização incompleta.

## 4. Coleta e geração de temperatura

A rotina `temp_sensor_core_init()` define os valores iniciais:

| Parâmetro | Valor inicial |
|---|---:|
| Intervalo | 1.000 ms |
| Limite mínimo | 18.000 m°C (18 °C) |
| Limite máximo | 35.000 m°C (35 °C) |
| Faixa gerada | 15.000 a 40.000 m°C |
| Capacidade do histórico | 32 amostras |

A primeira amostra é gerada imediatamente durante a inicialização. Em seguida, `delayed_work` agenda novas amostras de acordo com `interval_ms`.

A rotina de amostragem usa `get_random_u32()` para gerar um inteiro na faixa inclusiva de 15.000 a 40.000 milésimos de grau Celsius. A temperatura é armazenada em `temperature_mc`.

Cada amostra também contém:

- `timestamp_ns`: instante obtido por `ktime_get_ns()`;
- `sequence`: contador sequencial incrementado a cada amostra;
- `temperature_mc`: temperatura em milésimos de grau Celsius.

## 5. Histórico circular

O histórico é um vetor de 32 posições. `history_head` indica a próxima posição a ser preenchida e `history_count` informa quantas posições são válidas.

Quando o vetor está cheio, uma nova amostra substitui a mais antiga. A consulta por `TEMP_SENSOR_IOC_GET_HISTORY` reorganiza a resposta logicamente para apresentar as amostras da mais antiga para a mais recente, independentemente da posição física no vetor.

O histórico existe apenas na memória do kernel e é perdido quando o módulo é removido ou recarregado.

## 6. Limites e alertas

O sensor compara a nova temperatura com os limites configurados:

```text
alerta = (temperatura < limite_minimo) OU
         (temperatura > limite_maximo)
```

A igualdade com um dos limites não caracteriza ultrapassagem. Quando a condição é verdadeira:

- `alert_active` recebe verdadeiro;
- o contador `stats.alerts` é incrementado;
- uma mensagem de aviso é enviada ao log do kernel usando `pr_warn_ratelimited()`.

A função de limitação de taxa pode suprimir mensagens repetidas no log. O contador de alertas, por sua vez, é incrementado a cada amostra fora dos limites.

## 7. Fluxo de comunicação com aplicações

### 7.1 Via `/dev`

1. A aplicação abre `/dev/temp_sensor`.
2. O kernel associa o arquivo ao `file_operations` do driver.
3. A operação solicitada (`read`, `write` ou `ioctl`) chega à função correspondente.
4. A função valida os argumentos, acessa o estado protegido e, quando necessário, copia dados entre espaço de usuário e kernel.
5. A aplicação recebe os dados ou o código de erro.

### 7.2 Via `/proc`

1. A aplicação lê `/proc/temp_sensor` para receber o estado textual.
2. Para alterar parâmetros, escreve um comando `chave=valor`.
3. `temp_sensor_proc_write()` copia o texto recebido e chama `temp_sensor_core_apply_command()`.
4. A rotina central interpreta e valida o comando antes de modificar o estado.

## 8. Remoção do módulo

A função `temp_sensor_exit()`, registrada por `module_exit()`, remove a entrada de `/proc`, interrompe e aguarda o trabalho periódico, destrói o dispositivo e a classe, remove o `cdev` e libera o número major/minor.

A rotina `temp_sensor_core_exit()` marca `running` como falso e chama `cancel_delayed_work_sync()`. Assim, a remoção espera a rotina de amostragem terminar antes de liberar os recursos usados pelo sensor.

## 9. Makefile

O `Makefile` possui duas modalidades:

- Quando chamado diretamente, compila o módulo pelo sistema de build dos headers do kernel e compila os programas de usuário com o compilador C.
- Quando chamado pelo sistema de build do kernel, declara `temp_sensor.o` e os objetos que compõem o módulo.

O diretório dos headers é definido por `KDIR`, cujo padrão é `/lib/modules/$(uname -r)/build`.
