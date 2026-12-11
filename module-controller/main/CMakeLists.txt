idf_component_register(SRCS "main.c"
                            "status/module_status.c"
                            "modes/working/sensors.c"
                            "modes/working/dispenser.c"
                            "modes/working/check_dispenser.c"
                            "modes/idle/self_test.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES common bt)

if(CONFIG_COMM_TEST_ENABLED)
    target_link_libraries(${COMPONENT_LIB} PRIVATE idf::comm_test)
endif()
