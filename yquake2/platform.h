// SPDX-License-Identifier: GPL-2.0-only
#pragma once
int YQ_Builtin(const char *path);
#define dlopen YQ_Open
#define dlsym YQ_Symbol
#define dlclose YQ_Close
#define dlerror YQ_Error
#include <dlfcn.h>
