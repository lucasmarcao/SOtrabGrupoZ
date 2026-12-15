# Modelo de concorrência e sincronização

## 1. Situações de concorrência

O estado do sensor pode ser acessado por diferentes contextos:

- trabalho periódico (`delayed_work`) que gera amostras;
- processos que leem `/dev/temp_sensor`;
- processos que escrevem em `/dev/temp_sensor`;
- processos que enviam comandos `ioctl`;
- processos que leem ou escrevem `/proc/temp_sensor`.

Sem sincronização, esses acessos poderiam ocorrer simultaneamente e produzir leituras inconsistentes, perda de atualizações ou corrupção do histórico.

## 2. Mutex do dispositivo

A estrutura `struct temp_sensor_device`, declarada em `include/temp_sensor_internal.h`, possui o campo:

```c
struct mutex lock;
```

O mutex é inicializado em `temp_sensor_core_init()` e protege os dados compartilhados do sensor. As rotinas do núcleo seguem o padrão:

```c
mutex_lock(&sensor->lock);
/* acessar ou modificar estado compartilhado */
mutex_unlock(&sensor->lock);
```

O bloqueio é mantido durante o menor trecho necessário para acessar o estado.

## 3. Dados protegidos

O mutex protege, entre outros, os seguintes campos:

| Dados | Exemplos de operações protegidas |
|---|---|
| Configuração | `interval_ms`, `min_mc`, `max_mc` |
| Execução e alerta | `running`, `alert_active` |
| Amostra atual | `current_sample` |
| Histórico | vetor `history`, `history_head`, `history_count` |
| Sequência | `sequence` |
| Estatísticas | `stats.opens`, `stats.reads`, `stats.samples` e demais contadores |

A geração e gravação de uma amostra ocorre dentro da região protegida. A consulta do histórico copia as amostras para uma estrutura local enquanto mantém o mutex, de modo que a aplicação receba uma visão consistente do vetor.

## 4. Trabalho periódico

A rotina `temp_sensor_sample_work()` é executada pelo mecanismo de workqueue:

1. Obtém a estrutura `temp_sensor_device` a partir do `delayed_work`.
2. Adquire o mutex.
3. Verifica se `running` continua verdadeiro.
4. Se estiver em execução, gera e registra uma amostra.
5. Lê o intervalo atual.
6. Libera o mutex.
7. Agenda a próxima execução fora da região crítica.

A chamada `schedule_delayed_work()` ocorre após liberar o mutex. A alteração do intervalo usa `mod_delayed_work()` para reagendar a coleta de acordo com o novo valor.

## 5. Estatísticas

As funções `temp_sensor_stats_increment()` e `temp_sensor_stats_get()`, em `src/temp_sensor_stats.c`, utilizam o mesmo mutex do dispositivo.

Isso impede que duas operações incrementem simultaneamente um contador e percam uma atualização. Também garante que a cópia dos contadores seja feita enquanto nenhum outro contexto está modificando a estrutura de estatísticas.

As estatísticas fazem parte do mesmo estado compartilhado; não há um mutex separado para elas.

## 6. Cópia entre espaço de usuário e kernel

As funções de interface usam `copy_from_user()` para receber comandos/estruturas e `copy_to_user()` para devolver resultados.

As cópias são realizadas nas funções de interface, enquanto as rotinas centrais recebem estruturas do kernel. A lógica central protege o acesso ao estado com o mutex e não deve acessar diretamente ponteiros fornecidos pelo usuário.

Isso separa a validação de entrada e a transferência de dados da manipulação do estado interno.

## 7. Remoção segura

Durante a remoção:

1. A entrada `/proc` é removida.
2. `running` é alterado para falso sob proteção do mutex.
3. `cancel_delayed_work_sync()` cancela o trabalho agendado e aguarda uma execução em andamento terminar.
4. Os recursos do dispositivo de caractere são destruídos e o número major/minor é liberado.

O uso da variante síncrona de cancelamento evita que a rotina de amostragem continue acessando a estrutura depois da finalização do módulo.

## 8. Limite da consistência das leituras formatadas

A função que formata o estado obtém o status e as estatísticas por chamadas protegidas separadamente. Portanto, cada estrutura copiada é consistente, mas o conjunto inteiro da saída textual não representa necessariamente um único instante atômico: uma amostra ou contador pode mudar entre as duas consultas.

Para as operações que exigem cópia estruturada, os comandos `ioctl` usam as rotinas centrais para obter cada estrutura sob o mutex.

## 9. Resumo

O `mutex` é o mecanismo principal de exclusão mútua do projeto. Ele protege a leitura e a atualização do estado compartilhado, enquanto `delayed_work` executa a coleta sem bloquear permanentemente o processo de usuário. A remoção sincronizada do trabalho periódico completa o ciclo de vida seguro do módulo.
