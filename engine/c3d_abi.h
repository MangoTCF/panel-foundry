#pragma once

#include <stddef.h>

namespace wrsr::c3d {

// Windows x64 callable views of C3DDLL64.dll exports. Object pointers are
// borrowed from the game. Use a matching executable profile to resolve calls.
static_assert(sizeof(void*) == 8 && sizeof(float) == 4 &&
              sizeof(int) == 4 && sizeof(long) == 4 && sizeof(wchar_t) == 2);

struct Vector3 { float x, y, z; };
struct Color { float r, g, b, a; };
struct Rect { int left, top, right, bottom; };
static_assert(sizeof(Vector3) == 12 && offsetof(Vector3, z) == 8);
static_assert(sizeof(Color) == 16 && offsetof(Color, a) == 12);
static_assert(sizeof(Rect) == 16 && offsetof(Rect, right) == 8);

// Collision takes the vector by value. The x64 compiler passes it indirectly.
using PanelCollision = bool (*)(void* panel, Vector3 point, float xMargin, float yMargin);
using PanelDraw = void (*)(void* panel, float u0, float v0, float u1, float v1,
                          float rotation, bool applyColor);
using PanelBeginDraw = void (*)(void* panel, const char* shaderName, bool allowBatching);
using PanelEndDraw = void (*)(void* panel);
using PanelSetPosition = void (*)(void* panel, const Vector3* position);
using PanelSetDimensions = void (*)(void* panel, float width, float height);
using PanelSetColor = void (*)(void* panel, const Color* rgba);

using InputKeyState = bool (*)(const void* input, int key);
using InputConsumeKeyPress = bool (*)(void* input, int key);
using InputState = bool (*)(const void* input);
using InputConsumeLeftPress = bool (*)(void* input);
using InputSetKeyboardEnabled = void (*)(void* input, bool enabled);
using InputReadCharacter = wchar_t (*)(void* input);
// The return slot follows the implicit this pointer.
using InputMousePosition = Vector3* (*)(const void* input, Vector3* result);

// Treat returned language strings as borrowed read-only text.
using LanguageGetString = const wchar_t* (*)(void* language, int id);
using FontPrintLeft = void (*)(void* manager, void* font, float x, float y,
                               unsigned long color, const wchar_t* text);
using FontFlush = void (*)(void* manager, const char* shaderName);
using FontMeasureLeft = Rect* (*)(void* font, Rect* result, float x, float y, const wchar_t* text);

using CreateManagedTexture = void* (*)(void* renderer, const char* name);
using GetRenderingShader = void* (*)(void* renderer);
using LoadTexture2DFromMemory = int (*)(void* texture, const void* data, unsigned byteCount,
                                       int width, int height, unsigned options, int format);

} // namespace wrsr::c3d
