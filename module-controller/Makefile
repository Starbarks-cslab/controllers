include ../tools/idf.mk

ifeq ($(MODULE_HIL),1)
build flash flash-monitor monitor: IDF := $(IDF) -B build-hil -D MODULE_HIL=1
endif
