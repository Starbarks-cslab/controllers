#include "esp_trace.h"
#include "sdkconfig.h"

#if CONFIG_ESP_TRACE_TRANSPORT_APPTRACE
#include "esp_app_trace.h"
#endif

// ESP-IDF calls this override during early initialization, before app_main.
esp_trace_open_params_t esp_trace_get_user_params(void)
{
#if CONFIG_ESP_TRACE_TRANSPORT_APPTRACE
    static esp_apptrace_config_t config = APPTRACE_CONFIG_DEFAULT();
    return (esp_trace_open_params_t) {
        .encoder_name = "sysview",
        .transport_name = "apptrace",
        .transport_cfg = &config,
    };
#else
    return (esp_trace_open_params_t) {
        .encoder_name = "sysview",
        .transport_name = "analysis_serial",
    };
#endif
}
