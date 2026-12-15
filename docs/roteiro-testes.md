# Roteiro de testes do Sensor Virtual de Temperatura

## 1. Preparação do ambiente

Execute os testes em uma máquina Debian 13 com os headers do kernel em execução instalados.

```bash
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r) kmod
```

Na raiz do projeto, compile:

```bash
./scripts/build.sh
```

Confirme que os três artefatos existem:

```bash
ls -l temp_sensor.ko build/tools/temp_sensor_cli build/tools/temp_sensor_test
```

## 2. Carregar o módulo

```bash
sudo ./scripts/load.sh
```

Verifique o módulo, o dispositivo e a entrada de `/proc`:

```bash
lsmod | grep '^temp_sensor'
ls -l /dev/temp_sensor
cat /proc/temp_sensor
```

Resultado esperado: módulo listado, dispositivo de caractere disponível e conteúdo textual mostrando os parâmetros, a amostra atual, o estado e os contadores.

## 3. Testes da CLI

Execute cada comando e confira a resposta:

```bash
sudo ./build/tools/temp_sensor_cli status
sudo ./build/tools/temp_sensor_cli current
sudo ./build/tools/temp_sensor_cli history
sudo ./build/tools/temp_sensor_cli stats
```

Resultados esperados:

- `status`: apresenta temperatura atual, sequência, intervalo, limites, tamanho do histórico, alerta e estado de execução.
- `current`: apresenta uma amostra e seu timestamp monotônico.
- `history`: apresenta as amostras armazenadas em ordem cronológica.
- `stats`: apresenta os contadores de utilização.

Como a coleta é periódica, a temperatura e a sequência podem mudar entre comandos.

## 4. Testes de configuração

### 4.1 Intervalo válido

```bash
sudo ./build/tools/temp_sensor_cli interval 500
cat /proc/temp_sensor
```

Esperado: a configuração passa a exibir `interval_ms=500`.

### 4.2 Intervalos inválidos

```bash
sudo ./build/tools/temp_sensor_cli interval 10
sudo ./build/tools/temp_sensor_cli interval 70000
```

Esperado: a CLI rejeita os argumentos fora do intervalo de 100 a 60.000 ms. O driver também valida o valor recebido e retorna erro se uma aplicação tentar ignorar a validação da CLI.

### 4.3 Limites válidos

```bash
sudo ./build/tools/temp_sensor_cli limits 18 32
cat /proc/temp_sensor
```

Esperado: `min_mc=18000` e `max_mc=32000`.

### 4.4 Limites inválidos

```bash
sudo ./build/tools/temp_sensor_cli limits 40 20
sudo ./build/tools/temp_sensor_cli limits -100 200
```

Esperado: a CLI rejeita mínimo maior/igual ao máximo e temperaturas fora da faixa de -40 °C a 125 °C.

## 5. Teste da interface `/proc`

Consultar:

```bash
cat /proc/temp_sensor
```

Configurar intervalo:

```bash
printf 'interval_ms=750\n' | sudo tee /proc/temp_sensor
```

Configurar limites em milésimos de grau Celsius:

```bash
printf 'limits=19000,31000\n' | sudo tee /proc/temp_sensor
```

Alterar somente o mínimo:

```bash
printf 'min_mc=20000\n' | sudo tee /proc/temp_sensor
```

Alterar somente o máximo:

```bash
printf 'max_mc=33000\n' | sudo tee /proc/temp_sensor
```

Esperado: os campos correspondentes mudam quando o arquivo é lido novamente. Um comando inválido, por exemplo `interval_ms=10`, deve resultar em erro de escrita.

## 6. Teste de alertas

Abra um terminal para acompanhar o log:

```bash
sudo dmesg -w
```

Em outro terminal, configure uma faixa acima da máxima temperatura simulada:

```bash
sudo ./build/tools/temp_sensor_cli limits 40.001 41
```

Como o sensor gera valores entre 15,000 °C e 40,000 °C, cada amostra estará abaixo do limite mínimo de 40,001 °C. O log deve apresentar mensagens com o prefixo `temp_sensor: ALERTA` após as próximas amostras.

Confira também:

```bash
sudo ./build/tools/temp_sensor_cli status
sudo ./build/tools/temp_sensor_cli stats
```

Esperado: `alert_active` deve estar ativo e o contador `alerts` deve aumentar com as amostras fora dos limites. O kernel usa `pr_warn_ratelimited()`, portanto pode reduzir a quantidade de mensagens exibidas no log.

Restaure os limites padrão:

```bash
sudo ./build/tools/temp_sensor_cli limits 18 35
```

## 7. Teste do histórico circular

Configure um intervalo curto e aguarde mais de 32 coletas:

```bash
sudo ./build/tools/temp_sensor_cli interval 100
sleep 4
sudo ./build/tools/temp_sensor_cli history
```

Esperado: o histórico contém no máximo 32 amostras e, quando cheio, conserva as mais recentes. A saída é apresentada da mais antiga para a mais recente.

Limpe o histórico:

```bash
sudo ./build/tools/temp_sensor_cli clear-history
sudo ./build/tools/temp_sensor_cli history
```

Esperado: `Historico vazio.` até a próxima amostra ser registrada.

Restaure o intervalo padrão:

```bash
sudo ./build/tools/temp_sensor_cli interval 1000
```

## 8. Testes automatizados

Com o módulo carregado, execute:

```bash
sudo ./scripts/run-tests.sh
```

O programa `temp_sensor_test` verifica:

1. leitura textual pelo `read()`;
2. consulta da temperatura via `GET_CURRENT`, do estado completo via `GET_STATUS`, dos limites via `GET_LIMITS` e do histórico via `GET_HISTORY`;
3. configuração de intervalo válido e rejeição de intervalos abaixo do mínimo e acima do máximo (`EINVAL`);
4. configuração de limites válidos e rejeição de limites invertidos, iguais ou fora da faixa permitida (`EINVAL`);
5. rejeição de comando `ioctl` desconhecido (`ENOTTY`) e ponteiro nulo (`EFAULT`);
6. bloqueio de `ioctl` de escrita (`SET_INTERVAL`, `CLEAR_HISTORY`) em descritor aberto apenas para leitura (`EACCES`);
7. escrita textual válida via `write()` e rejeição de comando desconhecido, vazio, valor não numérico, byte NUL embutido (`EINVAL`) e escrita acima de 128 bytes (`E2BIG`);
8. consulta das estatísticas via `GET_STATS`;
9. limpeza do histórico (`CLEAR_HISTORY`) e confirmação de que ficou vazio.

Ao final, o programa tenta restaurar o intervalo e os limites padrão. O resultado esperado é `Resultado: 0 falha(s).`.

## 9. Teste de concorrência

Com o módulo carregado, abra múltiplos terminais e execute consultas repetidas em paralelo. Exemplo:

```bash
for i in $(seq 1 5); do
    (for j in $(seq 1 20); do
        sudo ./build/tools/temp_sensor_cli status >/dev/null || exit 1
    done) &
done
wait
```

Enquanto isso, em outro terminal, altere o intervalo ou consulte o histórico:

```bash
sudo ./build/tools/temp_sensor_cli interval 250
sudo ./build/tools/temp_sensor_cli history
```

Esperado: as operações terminam sem falha de acesso ou corrupção aparente dos dados. O estado compartilhado é protegido pelo mutex descrito em [`modelo-concorrencia.md`](modelo-concorrencia.md).

Esse cenário é um teste funcional de concorrência, não substitui ferramentas especializadas de detecção de condições de corrida.

## 10. Remoção do módulo

```bash
sudo ./scripts/unload.sh
```

Verifique:

```bash
lsmod | grep '^temp_sensor' || echo 'Módulo removido'
test ! -e /proc/temp_sensor && echo 'Entrada /proc removida'
test ! -e /dev/temp_sensor && echo 'Dispositivo removido'
```

Esperado: o módulo não aparece em `lsmod`, e as interfaces criadas pelo módulo não permanecem disponíveis.

## 11. Limpeza dos artefatos de compilação

Depois de remover o módulo:

```bash
make clean
```

Esse comando remove os objetos e binários gerados pela compilação. Não remove os arquivos-fonte, documentação ou scripts.
