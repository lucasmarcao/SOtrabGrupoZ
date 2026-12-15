# Sensor Virtual de Temperatura — Driver Linux

Projeto da disciplina **BCC5002 — Sistemas Operacionais**, da UTFPR — Campus Campo Mourão.

O projeto implementa um módulo carregável do kernel Linux que simula um sensor de temperatura. O módulo coleta valores periodicamente, mantém um histórico circular, permite configurar o intervalo e os limites de temperatura e registra alertas quando uma amostra ultrapassa esses limites.

> **Atenção:** este é um dispositivo inteiramente virtual. Os valores são gerados pelo kernel e não representam a temperatura real do computador.

## 1. Funcionalidades

- Coleta periódica por meio de `delayed_work`.
- Temperaturas simuladas entre **15,000 °C e 40,000 °C**.
- Histórico circular com as **32 amostras** mais recentes.
- Consulta da temperatura atual, do histórico, dos limites e do estado do sensor.
- Configuração do intervalo de coleta entre **100 ms e 60.000 ms**.
- Configuração dos limites mínimo e máximo.
- Registro de alertas no log do kernel quando a temperatura fica abaixo do mínimo ou acima do máximo.
- Estatísticas de aberturas, fechamentos, leituras, escritas, chamadas `ioctl`, amostras e alertas.
- Interface de caractere em `/dev/temp_sensor` e interface textual em `/proc/temp_sensor`.

## 2. Estrutura do projeto

```text
.
├── docs/
│   ├── arquitetura.md
│   ├── interface-ioctl.md
│   ├── interface-proc.md
│   ├── modelo-concorrencia.md
│   └── roteiro-testes.md
├── include/
│   ├── temp_sensor_commands.h
│   ├── temp_sensor_internal.h
│   ├── temp_sensor_ioctl.h
│   └── temp_sensor_types.h
├── scripts/
│   ├── build.sh
│   ├── load.sh
│   ├── run-tests.sh
│   └── unload.sh
├── src/
│   ├── main.c
│   ├── temp_sensor_core.c
│   ├── temp_sensor_fops.c
│   ├── temp_sensor_ioctl.c
│   ├── temp_sensor_proc.c
│   └── temp_sensor_stats.c
├── tools/
│   ├── temp_sensor_cli.c
│   └── temp_sensor_test.c
├── Makefile
└── README.md
```

## 3. Requisitos de compilação

O alvo é o Debian 13 com os headers correspondentes ao kernel em execução. Também são necessários `make`, um compilador C e as ferramentas para manipular módulos do kernel.

Instalação dos pacotes:

```bash
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r) kmod
```

Confirme se os headers correspondem ao kernel em execução:

```bash
uname -r
ls -ld /lib/modules/$(uname -r)/build
```

O `Makefile` usa, por padrão, `/lib/modules/$(uname -r)/build`. Caso os headers estejam em outro diretório, informe `KDIR` ao executar `make` ou os scripts.

## 4. Compilação

Na raiz do projeto:

```bash
make
```

Ou usando o script:

```bash
./scripts/build.sh
```

A compilação gera:

- `temp_sensor.ko`: módulo do kernel.
- `build/tools/temp_sensor_cli`: interface de linha de comando.
- `build/tools/temp_sensor_test`: programa de testes.

Alvos individuais:

```bash
make module   # somente o módulo do kernel
make tools    # somente os programas de espaço de usuário
make clean    # remove artefatos de compilação
make help     # lista os alvos disponíveis
```

Para selecionar outro diretório de headers:

```bash
make KDIR=/caminho/para/linux-headers
```

## 5. Carregamento e remoção

O carregamento e a remoção alteram o estado do kernel; execute-os com privilégios administrativos.

Carregar:

```bash
sudo ./scripts/load.sh
```

A alternativa manual é:

```bash
sudo insmod temp_sensor.ko
```

Verificar o módulo e as interfaces:

```bash
lsmod | grep '^temp_sensor'
ls -l /dev/temp_sensor
cat /proc/temp_sensor
```

Remover:

```bash
sudo ./scripts/unload.sh
```

A alternativa manual é:

```bash
sudo rmmod temp_sensor
```

O módulo cria e remove o dispositivo de caractere e a entrada de `/proc` durante seu ciclo de vida. Não é necessário criar ou apagar manualmente `/dev/temp_sensor`.

## 6. Utilização da CLI

Os exemplos abaixo partem do princípio de que o módulo já está carregado. Se as permissões do dispositivo forem restritas ao administrador, execute a CLI com `sudo`.

Consultar o estado completo:

```bash
sudo ./build/tools/temp_sensor_cli status
```

Consultar a temperatura atual:

```bash
sudo ./build/tools/temp_sensor_cli current
```

Consultar o histórico, da amostra mais antiga para a mais recente:

```bash
sudo ./build/tools/temp_sensor_cli history
```

Alterar o intervalo de coleta para 500 ms:

```bash
sudo ./build/tools/temp_sensor_cli interval 500
```

Configurar os limites para 18 °C e 32 °C:

```bash
sudo ./build/tools/temp_sensor_cli limits 18 32
```

Consultar estatísticas:

```bash
sudo ./build/tools/temp_sensor_cli stats
```

Limpar o histórico:

```bash
sudo ./build/tools/temp_sensor_cli clear-history
```

Para ver todos os comandos e argumentos aceitos:

```bash
./build/tools/temp_sensor_cli
```

## 7. Interface `/proc`

A entrada `/proc/temp_sensor` permite consultar o estado em formato texto e alterar parâmetros escrevendo comandos `chave=valor`.

Consultar:

```bash
cat /proc/temp_sensor
```

Alterar o intervalo para 500 ms:

```bash
printf 'interval_ms=500\n' | sudo tee /proc/temp_sensor
```

Configurar limites de 18,000 °C e 32,000 °C. A interface textual recebe os limites em milésimos de grau Celsius:

```bash
printf 'limits=18000,32000\n' | sudo tee /proc/temp_sensor
```

A documentação completa está em [`docs/interface-proc.md`](docs/interface-proc.md).

## 8. Alertas

O módulo compara cada amostra com os limites configurados. Quando a temperatura fica estritamente abaixo do mínimo ou estritamente acima do máximo, o kernel registra uma mensagem `WARN` com o prefixo `temp_sensor: ALERTA`.

Acompanhar o log em tempo real:

```bash
sudo dmesg -w
```

Para provocar alertas durante um teste, defina uma faixa acima de toda a faixa simulada:

```bash
sudo ./build/tools/temp_sensor_cli limits 40.001 41
```

Como o gerador produz valores de 15,000 °C a 40,000 °C, as amostras ficarão abaixo do limite mínimo de 40,001 °C. Depois do teste, restaure a configuração padrão:

```bash
sudo ./build/tools/temp_sensor_cli limits 18 35
```

O kernel pode limitar mensagens repetidas por meio de `pr_warn_ratelimited`; portanto, a quantidade de linhas visíveis no `dmesg` pode ser inferior à quantidade de amostras em alerta. O contador `alerts` registra cada amostra fora dos limites.

## 9. Testes

Com o módulo carregado, execute:

```bash
sudo ./scripts/run-tests.sh
```

O programa testa a leitura textual, consultas por `ioctl`, configuração válida e inválida do intervalo e dos limites, escrita textual, estatísticas e limpeza do histórico. Ao final, tenta restaurar o intervalo e os limites padrão.

O roteiro manual, os cenários adicionais e as limitações de cobertura estão descritos em [`docs/roteiro-testes.md`](docs/roteiro-testes.md).

## 10. Documentação técnica

- [`docs/arquitetura.md`](docs/arquitetura.md): organização dos componentes e fluxo de execução.
- [`docs/interface-ioctl.md`](docs/interface-ioctl.md): comandos `ioctl`, estruturas e códigos de retorno.
- [`docs/interface-proc.md`](docs/interface-proc.md): leitura e escrita em `/proc` e `/dev`.
- [`docs/modelo-concorrencia.md`](docs/modelo-concorrencia.md): sincronização e acesso concorrente.
- [`docs/roteiro-testes.md`](docs/roteiro-testes.md): procedimentos e resultados esperados.

## 11. Limitações conhecidas

- A temperatura é pseudoaleatória, não vem de um sensor físico.
- O histórico é volátil: é perdido quando o módulo é removido ou recarregado.
- O histórico armazena no máximo 32 amostras.
- O timestamp é obtido por `ktime_get_ns()` e representa tempo monotônico em nanossegundos, não uma data/hora civil.
- A interface de escrita textual aceita um comando por chamada, com tamanho inferior a 128 bytes.
- O programa de testes não cobre automaticamente todos os comandos `ioctl`; consulte o roteiro para verificações complementares.

## 12. Referências

1. PUGALIA, Anil Kumar. **Linux Device Drivers for Your Girl Friend — Introduction**. SysPlay. Disponível em: <https://sysplay.github.io/books/LinuxDrivers/book/Content/Part01.html>.
2. PUGALIA, Anil Kumar. **Writing Your First Linux Driver in the Classroom**. SysPlay. Disponível em: <https://sysplay.github.io/books/LinuxDrivers/book/Content/Part02.html>.
3. PUGALIA, Anil Kumar. **Linux Character Drivers — Introduction**. SysPlay. Disponível em: <https://sysplay.github.io/books/LinuxDrivers/book/Content/Part04.html>.
4. LINUX KERNEL DOCUMENTATION. **The Linux Kernel documentation**. Disponível em: <https://docs.kernel.org/>.
5. UTFPR. **Projeto — Escrevendo módulos do núcleo Linux**. Disciplina BCC5002 — Sistemas Operacionais, documento da atividade fornecido à equipe.

---

Projeto acadêmico — BCC5002 / UTFPR — Campus Campo Mourão.
