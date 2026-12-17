idf_component_register(SRCS "analysis.c" "serial_transport.c"
                       PRIV_REQUIRES esp_trace app_trace espressif__esp_sysview
                       WHOLE_ARCHIVE TRUE)

if(NOT CONFIG_ESP_TRACE_LIB_EXTERNAL OR
   NOT ((CONFIG_ESP_TRACE_TRANSPORT_APPTRACE AND CONFIG_APPTRACE_DEST_JTAG) OR
        CONFIG_ESP_TRACE_TRANSPORT_USB_SERIAL_JTAG))
    message(FATAL_ERROR "Analysis requires the settings in analysis/sdkconfig.defaults. Use make analysis-build with a fresh build-analysis/sdkconfig.")
endif()
