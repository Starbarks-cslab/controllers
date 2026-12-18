set(LOAD_CELL_DIR "../../../../module-controller/module/peripherals/load-cell")
idf_component_register(SRCS "test_load_cell.c" "${LOAD_CELL_DIR}/load_cell.c"
                       INCLUDE_DIRS "${LOAD_CELL_DIR}"
                       PRIV_REQUIRES esp_driver_gpio)
