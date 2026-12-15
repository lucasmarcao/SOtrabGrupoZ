#!/bin/sh
set -eu

if [ "$(id -u)" -ne 0 ]; then
    echo "ERRO: remova o módulo como administrador: sudo $0" >&2
    exit 1
fi

if ! grep -q '^temp_sensor ' /proc/modules; then
    echo "O módulo temp_sensor não está carregado."
    exit 0
fi

rmmod temp_sensor

if command -v udevadm >/dev/null 2>&1; then
    udevadm settle
fi

echo "Módulo temp_sensor removido."

if [ -e /proc/temp_sensor ] || [ -e /dev/temp_sensor ]; then
    echo "AVISO: uma das interfaces ainda aparece no sistema; verifique udev/devtmpfs." >&2
else
    echo "Interfaces /proc/temp_sensor e /dev/temp_sensor removidas."
fi
