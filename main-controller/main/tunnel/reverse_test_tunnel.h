/**
 * @brief Header file for reverse test tunnel functionality.
 * @note This is a test only utility to establish a reverse test 
 * tunnel with a local relay, so we can test the server running locally
 * with no AP
 * Initialize the worker once, then open the listeners after network setup.
 * They stay open so the relay can connect ahead of each request.
 * 
 * @file reverse_test_tunnel.h
 */

#pragma once

#include "esp_err.h"

esp_err_t reverse_test_tunnel_init(void);
esp_err_t reverse_test_tunnel_listen(void);
esp_err_t reverse_test_tunnel_start(void);
void reverse_test_tunnel_wait_closed(void);
