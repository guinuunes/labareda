#pragma once

#include "memory/process.hpp"
#include "sdk/math.hpp"
#include "sdk/offsets.hpp"

#include <string>
#include <vector>

namespace sdk {

inline uintptr_t ReadTypeInfo(uintptr_t gameAssembly, uintptr_t typeInfoRva) {
  return memory::g_proc.Read<uintptr_t>(gameAssembly + typeInfoRva);
}

inline uintptr_t ReadStaticFields(uintptr_t typeInfo) {
  if (!memory::Process::IsLikelyUserPtr(typeInfo))
    return 0;
  return memory::g_proc.Read<uintptr_t>(typeInfo + g_cfg.offsets.static_fields);
}

// Il2Cpp string: klass*, monitor*, int length @ +0x10, char16 data @ +0x14
inline std::string ReadIl2CppString(uintptr_t strPtr) {
  if (!memory::Process::IsLikelyUserPtr(strPtr))
    return {};

  const int32_t len = memory::g_proc.Read<int32_t>(strPtr + 0x10);
  if (len <= 0 || len > 256)
    return {};

  std::vector<char16_t> buf(static_cast<size_t>(len));
  if (!memory::g_proc.ReadRaw(strPtr + 0x14, buf.data(), buf.size() * sizeof(char16_t)))
    return {};

  std::string out;
  out.reserve(static_cast<size_t>(len));
  for (int32_t i = 0; i < len; ++i) {
    const char16_t c = buf[static_cast<size_t>(i)];
    out.push_back(c < 128 ? static_cast<char>(c) : '?');
  }
  return out;
}

inline uintptr_t Klass(uintptr_t obj) {
  if (!memory::Process::IsLikelyUserPtr(obj))
    return 0;
  return memory::g_proc.Read<uintptr_t>(obj);
}

// Walk parent chain for type match (BasePlayer or derived)
inline bool IsA(uintptr_t obj, uintptr_t targetTypeInfo, int maxDepth = 12) {
  uintptr_t k = Klass(obj);
  for (int i = 0; i < maxDepth && memory::Process::IsLikelyUserPtr(k); ++i) {
    if (k == targetTypeInfo)
      return true;
    // Il2CppClass_1.parent is at +0x58 in this dump's layout
    k = memory::g_proc.Read<uintptr_t>(k + 0x58);
  }
  return false;
}

}  // namespace sdk
