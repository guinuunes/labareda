#pragma once

#include <cstdint>
#include <string>

namespace sdk {

struct ResolvedTypeInfos {
  uintptr_t base_networkable = 0;
  uintptr_t base_player = 0;
  uintptr_t main_camera = 0;
  uintptr_t graphics = 0;  // ConVar.Graphics for FOV
  uintptr_t bn_rva = 0;
  uintptr_t bp_rva = 0;
  uintptr_t mc_rva = 0;
  uintptr_t gfx_rva = 0;
  bool scanned = false;
};

// Resolve TypeInfo pointers for key classes.
// 1) config RVAs
// 2) if null/invalid, scan GameAssembly data sections for Il2CppClass by name
ResolvedTypeInfos& ResolveTypeInfos(uintptr_t gameAssembly);

// Force re-scan next call
void ResetTypeInfoCache();

// Validate Il2CppClass* has expected name field
bool TypeInfoNameIs(uintptr_t typeInfo, const char* name);

// Optional namespace check (Il2CppClass +0x18)
bool TypeInfoNamespaceIs(uintptr_t typeInfo, const char* ns);

// Diagnostic: raw QWORD at ga+rva + RPM status
void DumpTypeInfoSlot(uintptr_t gameAssembly, uintptr_t rva, const char* label);

}  // namespace sdk
