#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
TEST_BIN="$PROJECT_ROOT/build/tools/temp_sensor_test"

if [ "$(id -u)" -ne 0 ]; then
    echo "ERRO: os testes precisam de acesso ao dispositivo; execute: sudo $0" >&2
    exit 1
fi

if ! grep -q '^temp_sensor ' /proc/modules; then
    echo "ERRO: o módulo temp_sensor não está carregado." >&2
    echo "Carregue-o com: sudo $PROJECT_ROOT/scripts/load.sh" >&2
    exit 1
fi

if [ ! -e /dev/temp_sensor ]; then
    echo "ERRO: /dev/temp_sensor não está disponível." >&2
    exit 1
fi

if [ ! -x "$TEST_BIN" ]; then
    echo "Compilando os programas de usuário..."
    make -C "$PROJECT_ROOT" tools
fi

if [ ! -x "$TEST_BIN" ]; then
    echo "ERRO: binário de testes não foi gerado: $TEST_BIN" >&2
    exit 1
fi

exec "$TEST_BIN"
