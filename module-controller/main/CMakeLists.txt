idf_component_register(SRCS "main.c"
                            "status/module_status.c"
                            "modes/working/sensors.c"
                            "modes/working/dispenser.c"
                            "modes/working/check_dispenser.c"
                            "modes/idle/self_test.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES common bt)
