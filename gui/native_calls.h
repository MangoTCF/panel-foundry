#pragma once

#include "wrsr_gui.h"
#include "../vendor/tesmio_api.h"

void setNativeCallHost(const TsmHost*);
void reserveNativeCallSpan(unsigned, size_t);
int hookNativeCall(unsigned, const unsigned char*, size_t, WrsrGuiCallHook, void*);
