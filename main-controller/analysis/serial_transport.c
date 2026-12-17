#include "sdkconfig.h"

#if CONFIG_ESP_TRACE_TRANSPORT_USB_SERIAL_JTAG
#include "esp_trace_registry.h"

static esp_trace_transport_vtable_t serial_vtable;

static esp_err_t serial_set_config(esp_trace_transport_t *transport,
                                  esp_trace_transport_cfg_key_t key, const void *value)
{
    const esp_trace_transport_vtable_t *base = esp_trace_find_transport("usb_serial_jtag");
    // Never wait for USB inside the scheduler/ISR tracing critical section.
    uint32_t no_wait = 0;
    return base->set_config(transport, key,
                           key == ESP_TRACE_TRANSPORT_CFG_FLUSH_TMO ? &no_wait : value);
}

static esp_trace_link_types_t multicore_link_type(esp_trace_transport_t *transport)
{
    (void)transport;
    // SystemView enables both cores and tags event IDs only for this link type.
    return ESP_TRACE_LINK_DEBUG_PROBE;
}

static esp_err_t serial_init(esp_trace_transport_t *transport, const void *config)
{
    const esp_trace_transport_vtable_t *base = esp_trace_find_transport("usb_serial_jtag");
    if (base == NULL) {
        return ESP_ERR_NOT_FOUND;
    }
    serial_vtable = *base;
    serial_vtable.init = serial_init;
    serial_vtable.set_config = serial_set_config;
    serial_vtable.get_link_type = multicore_link_type;
    return base->init(transport, config);
}

static esp_trace_transport_vtable_t serial_vtable = {
    .init = serial_init,
};

ESP_TRACE_REGISTER_TRANSPORT("analysis_serial", &serial_vtable);
#endif
