set(comm_test_dependency)
if(COMM_TEST)
    list(APPEND comm_test_dependency comm_test)
endif()

idf_component_register(SRCS "main.c"
                            "status/module_status.c"
                            "modes/working/sensors.c"
                            "modes/working/dispenser.c"
                            "modes/working/check_dispenser.c"
                            "modes/idle/self_test.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES common bt ${comm_test_dependency})
