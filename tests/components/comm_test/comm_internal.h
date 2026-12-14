#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sdkconfig.h"

/* Joins Wi-Fi and synchronizes the clock; returns once both are done. */
void comm_net_start(void);

/* UTC time as 2026-12-03T10:00:00.000Z; every call returns a later value. */
void comm_timestamp(char *out, size_t size);

/* A random 32-digit identifier for an event. */
void comm_event_id(char *out, size_t size);

typedef struct {
    uint32_t sent;   /* handed to the client */
    uint32_t acked;  /* acknowledged by the broker (QoS 1) */
    uint32_t failed; /* not sent: disconnected or refused by the client */
} comm_mqtt_counters_t;

bool comm_mqtt_enabled(void);
void comm_mqtt_start(const char *username, const char *password);
/* Publishes with QoS 1. An acknowledgement does not prove the broker's ACL
 * accepted the message: a denied publish is acknowledged and dropped. */
bool comm_mqtt_publish(const char *topic, const char *payload, bool retain);
comm_mqtt_counters_t comm_mqtt_counters(void);

typedef struct {
    uint32_t ok;     /* 2xx */
    uint32_t failed; /* other status, or no answer */
} comm_http_counters_t;

bool comm_http_enabled(void);
/* Returns the HTTP status, or -1 when the server did not answer. The start of
 * the response body is copied to `response`. `body` may be NULL. */
int comm_http_request(const char *method, const char *path, const char *card,
                      const char *body, char *response, size_t response_size);
comm_http_counters_t comm_http_counters(void);
