#pragma once
#include "jobs.h"
#include <esp_http_server.h>

esp_err_t issueKeyChallenge(httpd_req_t *req);
bool readKeyJob(httpd_req_t *req, Job &job);
void freeJobPayload(Job &job);
void discardChallenge();
