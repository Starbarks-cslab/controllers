# Rules shared by both controllers; included by each project's Makefile.
#
#   make build
#   make flash          [PORT=COM9]
#   make flash-monitor  [PORT=COM9]
#   make monitor        [PORT=COM9]
#   make ports          lists the ports and the board on each (resets the boards)
#
# ESP-IDF is activated for the command when the calling shell has not done it.
# Without PORT, idf.py picks a port itself; set it when both boards are plugged in.

ifeq ($(OS),Windows_NT)
IDF := powershell -NoProfile -ExecutionPolicy Bypass -File ../tools/idf.ps1
else
IDF := bash ../tools/idf.sh
endif

ifdef PORT
PORT_ARG := -p $(PORT)
endif

.PHONY: build flash flash-monitor monitor ports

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
