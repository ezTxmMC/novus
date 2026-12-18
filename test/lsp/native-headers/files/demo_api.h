#ifndef DEMO_API_H
#define DEMO_API_H

#include "demo_types.h"

#define DEMO_VERSION 2

int demoInit(int deviceId);
int demoCopy(void* dst, const void* src, size_t bytes, DemoKind kind);

#endif
