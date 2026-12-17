include ../tools/idf.mk

ANALYSIS_IDF = $(IDF) -B build-analysis -D MACHINE_ANALYSIS=ON \
	-D SDKCONFIG=build-analysis/sdkconfig \
	-D SDKCONFIG_DEFAULTS="sdkconfig.defaults;$(if $(wildcard sdkconfig),sdkconfig;)analysis/sdkconfig.defaults"
TRACE_FILE ?= analysis/captures/scheduling.SVDat
TRACE_SECONDS ?= 60

ANALYSIS_SERIAL_IDF = $(IDF) -B build-analysis-serial -D MACHINE_ANALYSIS_SERIAL=ON \
	-D SDKCONFIG=build-analysis-serial/sdkconfig \
	-D SDKCONFIG_DEFAULTS="sdkconfig.defaults;$(if $(wildcard sdkconfig),sdkconfig;)analysis/sdkconfig.defaults;analysis/sdkconfig.serial.defaults"

.PHONY: analysis-serial-build
analysis-serial-build:
	$(ANALYSIS_SERIAL_IDF) build

.PHONY: analysis-build analysis-flash analysis-capture

analysis-build:
	$(ANALYSIS_IDF) build

analysis-flash:
	$(ANALYSIS_IDF) $(PORT_ARG) flash

analysis-capture:
	bash analysis/capture.sh "$(TRACE_FILE)" "$(TRACE_SECONDS)"
