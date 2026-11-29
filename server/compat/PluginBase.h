// Portable stand-in used only by the non-Windows server build.
#pragma once
#define PLUGIN_API
#define VALIDATE_SIZE(s, size) static_assert(sizeof(s) == size)
