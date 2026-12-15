#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
MODULE="$PROJECT_ROOT/temp_sensor.ko"

if [ "$(id -u)" -ne 0 ]; then
    echo "ERRO: carregue o módulo como administrador: sudo $0" >&2
    exit 1
fi

if [ ! -f "$MODULE" ]; then
    echo "ERRO: $MODULE não encontrado." >&2
    echo "Compile primeiro com: $PROJECT_ROOT/scripts/build.sh" >&2
    exit 1
fi

if grep -q '^temp_sensor ' /proc/modules; then
    echo "O módulo temp_sensor já está carregado."
else
    insmod "$MODULE"
    echo "Módulo temp_sensor carregado."
fi

if command -v udevadm >/dev/null 2>&1; then
    udevadm settle
fi

if [ ! -e /dev/temp_sensor ]; then
    echo "AVISO: /dev/temp_sensor ainda não está disponível." >&2
    echo "Verifique se devtmpfs/udev está ativo e consulte: dmesg | tail" >&2
    exit 1
fi

if [ ! -e /proc/temp_sensor ]; then
    echo "ERRO: /proc/temp_sensor não foi criado." >&2
    exit 1
fi

printf 'Dispositivo: %s\n' /dev/temp_sensor
printf 'Interface proc: %s\n' /proc/temp_sensor
