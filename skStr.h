#pragma once

// Stub for skCrypt used by modified imgui_impl_dx11.cpp
struct skCrypt_t {
  const char* s;
  const char* decrypt() const { return s; }
};

inline skCrypt_t skCrypt(const char* str) { return skCrypt_t{str}; }
