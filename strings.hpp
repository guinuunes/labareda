#pragma once

#include "xorstr.hpp"

// Compile-time encrypted string helpers (ext/xorstr.hpp)
// Usage: XS("GameLauncher.exe")  /  XSW(L"GameAssembly.dll")

#define XS(str)  (_xor_(str).c_str())
#define XSW(str) (_xor_(str).c_str())
