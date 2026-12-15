ifneq ($(KERNELRELEASE),)

obj-m += temp_sensor.o
temp_sensor-y := \
	src/main.o \
	src/temp_sensor_core.o \
	src/temp_sensor_fops.o \
	src/temp_sensor_ioctl.o \
	src/temp_sensor_proc.o \
	src/temp_sensor_stats.o

ccflags-y += -I$(src)/include

else

.DEFAULT_GOAL := all

KDIR ?= /lib/modules/$(shell uname -r)/build
CC ?= gcc
CPPFLAGS += -Iinclude
CFLAGS ?= -O2 -Wall -Wextra -Wpedantic -std=c11
BUILD_DIR := build/tools

.PHONY: all module tools clean help

all: module tools

module:
	@test -d "$(KDIR)" || { \
		echo "ERRO: headers do kernel nao encontrados em: $(KDIR)"; \
		echo "Instale os headers correspondentes ao kernel em execucao."; \
		exit 1; \
	}
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

tools: $(BUILD_DIR)/temp_sensor_cli $(BUILD_DIR)/temp_sensor_test

$(BUILD_DIR):
	mkdir -p "$@"

$(BUILD_DIR)/temp_sensor_cli: tools/temp_sensor_cli.c include/temp_sensor_types.h include/temp_sensor_commands.h include/temp_sensor_ioctl.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) "$<" -o "$@"

$(BUILD_DIR)/temp_sensor_test: tools/temp_sensor_test.c include/temp_sensor_types.h include/temp_sensor_commands.h include/temp_sensor_ioctl.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) "$<" -o "$@"

clean:
	@if test -d "$(KDIR)"; then \
		$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean; \
	fi
	rm -rf build

help:
	@echo "make          - compila o modulo do kernel e os programas de usuario"
	@echo "make module   - compila temp_sensor.ko"
	@echo "make tools    - compila a CLI e o programa de testes"
	@echo "make clean    - remove os artefatos de compilacao"
	@echo "KDIR=...      - permite informar outro diretorio de headers do kernel"

endif
