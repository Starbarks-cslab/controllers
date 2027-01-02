CC ?= cc
DRIVER = ../../main-controller/main/drivers/gpio

.PHONY: test
test:
	@set -eu; binary=$$(mktemp /tmp/cslab-input-filter.XXXXXX); \
	trap 'rm -f "$$binary"' EXIT; \
	$(CC) -std=c11 -Wall -Wextra -Werror -I$(DRIVER) test_input_filter.c $(DRIVER)/input_filter.c -o "$$binary"; \
	"$$binary"; \
	$(CC) -std=c11 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -Istubs -I$(DRIVER) test_input_isr.c $(DRIVER)/input_filter.c -Wl,--gc-sections -o "$$binary"; \
	"$$binary"; \
	$(CC) -std=c11 -Wall -Wextra -Werror -I$(DRIVER) ../../main-controller/tests/input_state_test.c $(DRIVER)/input_filter.c -o "$$binary"; \
	"$$binary"; \
	$(CC) -std=c11 -Wall -Wextra -Werror -I../../main-controller/main/state test_menu_index.c -o "$$binary"; \
	"$$binary"; \
	$(CC) -std=c11 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -Istubs test_selection_move.c -Wl,--gc-sections -o "$$binary"; \
	"$$binary"
