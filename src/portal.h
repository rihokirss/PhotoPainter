#pragma once
#include "gallery.h"
#include "jobs.h"

bool startPortal(Gallery &gallery, bool setup = false);
bool stopPortal();
void publishNetworks(const String &value);
void setupState(const char *state, bool accept);
void publishStatus(const String &value);
