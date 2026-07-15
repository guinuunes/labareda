#pragma once

#include "memory/process.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <windows.h>

namespace memory {

struct PeSection {
  char name[9]{};
  uintptr_t rva = 0;
  uintptr_t size = 0;
  DWORD characteristics = 0;
};

struct ModuleInfo {
  uintptr_t base = 0;
  uint32_t size_of_image = 0;
  std::vector<PeSection> sections;
  bool ok = false;
};

inline bool ReadModuleInfo(uintptr_t base, ModuleInfo& out) {
  out = {};
  out.base = base;
  if (!base)
    return false;

  IMAGE_DOS_HEADER dos{};
  if (!g_proc.Read(base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE)
    return false;

  IMAGE_NT_HEADERS64 nt{};
  if (!g_proc.Read(base + static_cast<uintptr_t>(dos.e_lfanew), nt) ||
      nt.Signature != IMAGE_NT_SIGNATURE)
    return false;

  out.size_of_image = nt.OptionalHeader.SizeOfImage;
  const uintptr_t firstSection =
      base + static_cast<uintptr_t>(dos.e_lfanew) +
      offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;

  for (unsigned i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
    IMAGE_SECTION_HEADER sh{};
    if (!g_proc.Read(firstSection + i * sizeof(IMAGE_SECTION_HEADER), sh))
      break;
    PeSection sec{};
    std::memcpy(sec.name, sh.Name, 8);
    sec.name[8] = 0;
    sec.rva = sh.VirtualAddress;
    sec.size = sh.Misc.VirtualSize ? sh.Misc.VirtualSize : sh.SizeOfRawData;
    sec.characteristics = sh.Characteristics;
    out.sections.push_back(sec);
  }

  out.ok = out.size_of_image > 0;
  return out.ok;
}

inline bool IsReadableDataSection(const PeSection& s) {
  // initialized data / read / write data — skip pure executable code
  const bool exec = (s.characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
  const bool read = (s.characteristics & IMAGE_SCN_MEM_READ) != 0;
  if (!read || exec)
    return false;
  return s.size > 0;
}

}  // namespace memory
