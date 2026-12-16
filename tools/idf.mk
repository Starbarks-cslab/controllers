# Rules shared by both controllers; included by each project's Makefile.
#
#   make build
#   make flash          [PORT=COM9]
#   make flash-monitor  [PORT=COM9]
#   make monitor        [PORT=COM9]
#   make ports          lists the ports and the board on each (resets the boards)
#   make relay ESP_IP=<address>  relays the main controller's startup request
#
# ESP-IDF is activated for the command when the calling shell has not done it.
# Without PORT, idf.py picks a port itself; set it when both boards are plugged in.

# Folder of this file, so projects at any depth can include it.
TOOLS := $(dir $(lastword $(MAKEFILE_LIST)))

ifeq ($(OS),Windows_NT)
IDF := powershell -NoProfile -ExecutionPolicy Bypass -File $(TOOLS)idf.ps1
PYTHON ?= py -3
else
IDF := bash $(TOOLS)idf.sh
PYTHON ?= python3
endif

ifdef PORT
PORT_ARG := -p $(PORT)
endif

.PHONY: build flash flash-monitor monitor ports relay

build:
	$(IDF) build

flash:
	$(IDF) $(PORT_ARG) flash

flash-monitor:
	$(IDF) $(PORT_ARG) flash monitor

monitor:
	$(IDF) $(PORT_ARG) monitor

ports:
	@$(IDF) ports

relay:
	$(if $(strip $(ESP_IP)),,$(error Set ESP_IP to the ESP's Wi-Fi address))
	$(PYTHON) ../tools/relay/reverse_test_relay.py "$(ESP_IP)"
