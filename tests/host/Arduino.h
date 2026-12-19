#pragma once
// Minimal host shim for the panel-independent room renderer.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define ps_calloc calloc
#define constrain(v, lo, hi) std::clamp((v), (lo), (hi))
#define ps_malloc malloc
inline void delay(int) {}
