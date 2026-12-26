PYTHON ?= python3
MAIN_PORT ?= COM5
MODULE_PORT ?= COM9
HOST_IP ?=
ESP_IP ?=

.PHONY: local-test local-test-plan

local-test:
	$(PYTHON) tools/local_test.py --main-port "$(MAIN_PORT)" --module-port "$(MODULE_PORT)" $(if $(HOST_IP),--host-ip "$(HOST_IP)") $(if $(ESP_IP),--esp-ip "$(ESP_IP)")

local-test-plan:
	$(PYTHON) tools/local_test.py --dry-run --main-port "$(MAIN_PORT)" --module-port "$(MODULE_PORT)" $(if $(HOST_IP),--host-ip "$(HOST_IP)") $(if $(ESP_IP),--esp-ip "$(ESP_IP)")
