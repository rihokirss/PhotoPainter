#pragma once
#include <Arduino.h>
#include <esp_http_client.h>

int checkOpenAIKey(const String &key);

// All requests go to a fixed HTTPS origin. The caller owns the response sink.
int postOpenAI(const char *url, const String &key, const char *body, size_t length, int timeoutMs,
               http_event_handle_cb callback, void *sink);
