#pragma once
#include <esp_http_server.h>
esp_err_t otaInfo(httpd_req_t *req);
esp_err_t otaUpload(httpd_req_t *req);
bool verifyRelease(const char *text, const char *signature, const char *hash, uint8_t digest[32]);
