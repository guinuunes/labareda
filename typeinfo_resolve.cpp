#include "sdk/typeinfo_resolve.hpp"

#include "memory/module_info.hpp"
#include "memory/process.hpp"
#include "sdk/offsets.hpp"
#include "util/log.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace sdk {
namespace {

ResolvedTypeInfos g_resolved{};
bool g_diag_once = false;

bool ReadCString(uintptr_t addr, char* out, size_t maxLen) {
  if (!memory::Process::IsLikelyUserPtr(addr) || !out || maxLen < 2)
    return false;
  std::memset(out, 0, maxLen);
  if (!memory::g_proc.ReadRaw(addr, out, maxLen - 1))
    return false;
  out[maxLen - 1] = 0;
  for (size_t i = 0; i < maxLen - 1 && out[i]; ++i) {
    const unsigned char c = static_cast<unsigned char>(out[i]);
    if (c < 32 || c > 126)
      return false;
  }
  return out[0] != 0;
}

bool TypeInfoNameIsImpl(uintptr_t typeInfo, const char* name) {
  if (!memory::Process::IsLikelyUserPtr(typeInfo) || !name)
    return false;
  const uintptr_t namePtr = memory::g_proc.Read<uintptr_t>(typeInfo + 0x10);
  char buf[128]{};
  if (!ReadCString(namePtr, buf, sizeof(buf)))
    return false;
  return std::strcmp(buf, name) == 0;
}

uintptr_t TryRva(uintptr_t gameAssembly, uintptr_t rva, const char* expectName,
                 uint32_t sizeOfImage) {
  if (!rva || !gameAssembly)
    return 0;
  if (sizeOfImage && rva >= sizeOfImage) {
    LOG_WRN("RVA 0x%llX outside SizeOfImage 0x%X for %s",
            static_cast<unsigned long long>(rva), sizeOfImage, expectName);
    return 0;
  }

  uintptr_t slot = 0;
  if (!memory::g_proc.Read(gameAssembly + rva, slot)) {
    LOG_WRN("RPM fail @ %s slot ga+0x%llX err=%lu", expectName,
            static_cast<unsigned long long>(rva), GetLastError());
    return 0;
  }
  if (!memory::Process::IsLikelyUserPtr(slot))
    return 0;

  if (TypeInfoNameIsImpl(slot, expectName))
    return slot;

  const uintptr_t second = memory::g_proc.Read<uintptr_t>(slot);
  if (memory::Process::IsLikelyUserPtr(second) && TypeInfoNameIsImpl(second, expectName))
    return second;

  return 0;
}

uintptr_t FindStringInModule(uintptr_t base, const memory::ModuleInfo& mi, const char* needle) {
  const size_t nlen = std::strlen(needle);
  std::vector<char> buf(0x10000);
  for (const auto& sec : mi.sections) {
    if (!(sec.characteristics & IMAGE_SCN_MEM_READ))
      continue;
    uintptr_t off = 0;
    while (off < sec.size) {
      const size_t chunk = static_cast<size_t>(
          (std::min)(static_cast<uintptr_t>(buf.size()), sec.size - off));
      const uintptr_t addr = base + sec.rva + off;
      if (memory::g_proc.ReadRaw(addr, buf.data(), chunk)) {
        for (size_t i = 0; i + nlen < chunk; ++i) {
          if (std::memcmp(buf.data() + i, needle, nlen) == 0 && buf[i + nlen] == 0)
            return addr + i;
        }
      }
      if (chunk <= nlen + 1)
        break;
      off += chunk - nlen;
    }
  }
  return 0;
}

bool AllCoreFound(const ResolvedTypeInfos& r) {
  return r.base_networkable && r.base_player && r.main_camera && r.graphics;
}

// Single pass: find BN / BP / MC / ConVar.Graphics TypeInfo globals
void ScanAllTypeInfos(uintptr_t base, const memory::ModuleInfo& mi, uintptr_t strBN,
                      uintptr_t strBP, uintptr_t strMC, uintptr_t strGfx,
                      ResolvedTypeInfos& r) {
  std::vector<uintptr_t> chunk(0x2000 / sizeof(uintptr_t));

  auto tryCandidate = [&](uintptr_t candidate, uintptr_t globalRva) {
    if (!memory::Process::IsLikelyUserPtr(candidate))
      return;
    const uintptr_t namePtr = memory::g_proc.Read<uintptr_t>(candidate + 0x10);

    if (strBN && namePtr == strBN && !r.base_networkable &&
        TypeInfoNameIsImpl(candidate, "BaseNetworkable")) {
      r.base_networkable = candidate;
      r.bn_rva = globalRva;
      LOG_INF("scan found BaseNetworkable TypeInfo=0x%llX RVA=0x%llX",
              static_cast<unsigned long long>(candidate),
              static_cast<unsigned long long>(globalRva));
    } else if (strBP && namePtr == strBP && !r.base_player &&
               TypeInfoNameIsImpl(candidate, "BasePlayer")) {
      r.base_player = candidate;
      r.bp_rva = globalRva;
      LOG_INF("scan found BasePlayer TypeInfo=0x%llX RVA=0x%llX",
              static_cast<unsigned long long>(candidate),
              static_cast<unsigned long long>(globalRva));
    } else if (strMC && namePtr == strMC && !r.main_camera &&
               TypeInfoNameIsImpl(candidate, "MainCamera")) {
      r.main_camera = candidate;
      r.mc_rva = globalRva;
      LOG_INF("scan found MainCamera TypeInfo=0x%llX RVA=0x%llX",
              static_cast<unsigned long long>(candidate),
              static_cast<unsigned long long>(globalRva));
    } else if (!r.graphics) {
      // Do NOT require namePtr == strGfx — multiple "Graphics" string instances exist
      if (TypeInfoNameIsImpl(candidate, "Graphics")) {
        char ns[64]{};
        const uintptr_t nsPtr = memory::g_proc.Read<uintptr_t>(candidate + 0x18);
        ReadCString(nsPtr, ns, sizeof(ns));
        if (std::strcmp(ns, "ConVar") == 0) {
          // sanity: statics should hold a FOV-like float at +0x18
          const uintptr_t st =
              memory::g_proc.Read<uintptr_t>(candidate + 0xB8);  // static_fields
          float fovProbe = 0.f;
          if (memory::Process::IsLikelyUserPtr(st))
            fovProbe = memory::g_proc.Read<float>(st + 0x18);
          r.graphics = candidate;
          r.gfx_rva = globalRva;
          LOG_INF("scan found ConVar.Graphics TypeInfo=0x%llX RVA=0x%llX fovProbe=%.1f",
                  static_cast<unsigned long long>(candidate),
                  static_cast<unsigned long long>(globalRva), fovProbe);
        }
      }
    }
  };

  for (const auto& sec : mi.sections) {
    if (!memory::IsReadableDataSection(sec))
      continue;
    if (AllCoreFound(r))
      break;

    uintptr_t off = 0;
    while (off + 8 <= sec.size) {
      if (AllCoreFound(r))
        break;

      size_t bytes = static_cast<size_t>(
          (std::min)(static_cast<uintptr_t>(chunk.size() * sizeof(uintptr_t)), sec.size - off));
      bytes &= ~static_cast<size_t>(7);
      if (bytes < 8)
        break;

      const uintptr_t addr = base + sec.rva + off;
      if (memory::g_proc.ReadRaw(addr, chunk.data(), bytes)) {
        const size_t count = bytes / sizeof(uintptr_t);
        for (size_t i = 0; i < count; ++i) {
          tryCandidate(chunk[i], sec.rva + off + i * sizeof(uintptr_t));
          if (AllCoreFound(r))
            break;
        }
      }
      off += bytes;
    }
  }
}

}  // namespace

bool TypeInfoNameIs(uintptr_t typeInfo, const char* name) {
  return TypeInfoNameIsImpl(typeInfo, name);
}

bool TypeInfoNamespaceIs(uintptr_t typeInfo, const char* ns) {
  if (!memory::Process::IsLikelyUserPtr(typeInfo) || !ns)
    return false;
  const uintptr_t nsPtr = memory::g_proc.Read<uintptr_t>(typeInfo + 0x18);
  char buf[128]{};
  if (!ReadCString(nsPtr, buf, sizeof(buf)))
    return false;
  return std::strcmp(buf, ns) == 0;
}

void ResetTypeInfoCache() { g_resolved = {}; g_diag_once = false; }

void DumpTypeInfoSlot(uintptr_t gameAssembly, uintptr_t rva, const char* label) {
  if (!gameAssembly || !rva)
    return;
  uintptr_t val = 0;
  const bool ok = memory::g_proc.Read(gameAssembly + rva, val);
  LOG_INF("slot %s ga+0x%llX raw=0x%llX rpm=%s err=%lu", label,
          static_cast<unsigned long long>(rva), static_cast<unsigned long long>(val),
          ok ? "ok" : "FAIL", ok ? 0UL : GetLastError());
}

ResolvedTypeInfos& ResolveTypeInfos(uintptr_t gameAssembly) {
  if (g_resolved.scanned)
    return g_resolved;

  ResolvedTypeInfos r{};
  r.scanned = true;

  memory::ModuleInfo mi{};
  if (!memory::ReadModuleInfo(gameAssembly, mi)) {
    LOG_ERR("cannot parse GameAssembly PE");
  } else {
    LOG_INF("GameAssembly SizeOfImage=0x%X sections=%zu", mi.size_of_image, mi.sections.size());
  }

  const auto& o = g_cfg.offsets;

  if (!g_diag_once) {
    g_diag_once = true;
    IMAGE_DOS_HEADER dos{};
    if (memory::g_proc.Read(gameAssembly, dos))
      LOG_INF("RPM probe MZ=0x%X", dos.e_magic);
    else
      LOG_ERR("RPM probe failed err=%lu", GetLastError());
    DumpTypeInfoSlot(gameAssembly, o.BaseNetworkable_TypeInfo, "BaseNetworkable");
    DumpTypeInfoSlot(gameAssembly, o.BasePlayer_TypeInfo, "BasePlayer");
    DumpTypeInfoSlot(gameAssembly, o.MainCamera_TypeInfo, "MainCamera");
    DumpTypeInfoSlot(gameAssembly, o.Graphics_TypeInfo, "ConVar.Graphics");
  }

  r.base_networkable =
      TryRva(gameAssembly, o.BaseNetworkable_TypeInfo, "BaseNetworkable", mi.size_of_image);
  r.base_player = TryRva(gameAssembly, o.BasePlayer_TypeInfo, "BasePlayer", mi.size_of_image);
  r.main_camera = TryRva(gameAssembly, o.MainCamera_TypeInfo, "MainCamera", mi.size_of_image);
  r.graphics = TryRva(gameAssembly, o.Graphics_TypeInfo, "Graphics", mi.size_of_image);
  if (r.graphics && !TypeInfoNamespaceIs(r.graphics, "ConVar")) {
    // wrong Graphics class (e.g. UnityEngine.Graphics)
    r.graphics = 0;
  }
  r.bn_rva = o.BaseNetworkable_TypeInfo;
  r.bp_rva = o.BasePlayer_TypeInfo;
  r.mc_rva = o.MainCamera_TypeInfo;
  r.gfx_rva = o.Graphics_TypeInfo;

  // BN+BP enough to play; still try to fill missing via scan (esp. Graphics FOV)
  if (r.base_networkable && r.base_player && r.main_camera && r.graphics) {
    g_resolved = r;
    LOG_INF("TypeInfo via config RVA OK BN/BP/MC/Graphics");
    return g_resolved;
  }

  if (!mi.ok) {
    g_resolved = r;
    return g_resolved;
  }

  if (!r.base_networkable || !r.base_player || !r.main_camera || !r.graphics)
    LOG_WRN("TypeInfo incomplete (BN=%d BP=%d MC=%d Gfx=%d) — scanning...",
            (int)!!r.base_networkable, (int)!!r.base_player, (int)!!r.main_camera,
            (int)!!r.graphics);

  const uintptr_t strBN = FindStringInModule(gameAssembly, mi, "BaseNetworkable");
  const uintptr_t strBP = FindStringInModule(gameAssembly, mi, "BasePlayer");
  const uintptr_t strMC = FindStringInModule(gameAssembly, mi, "MainCamera");
  const uintptr_t strGfx = FindStringInModule(gameAssembly, mi, "Graphics");
  LOG_DBG("name strings BN=0x%llX BP=0x%llX MC=0x%llX Gfx=0x%llX",
          static_cast<unsigned long long>(strBN), static_cast<unsigned long long>(strBP),
          static_cast<unsigned long long>(strMC), static_cast<unsigned long long>(strGfx));

  ScanAllTypeInfos(gameAssembly, mi, strBN, strBP, strMC, strGfx, r);

  if (r.bn_rva)
    g_cfg.offsets.BaseNetworkable_TypeInfo = r.bn_rva;
  if (r.bp_rva)
    g_cfg.offsets.BasePlayer_TypeInfo = r.bp_rva;
  if (r.mc_rva)
    g_cfg.offsets.MainCamera_TypeInfo = r.mc_rva;
  if (r.gfx_rva)
    g_cfg.offsets.Graphics_TypeInfo = r.gfx_rva;

  if (!r.base_networkable)
    LOG_ERR("could not resolve BaseNetworkable TypeInfo");
  if (!r.graphics)
    LOG_WRN("ConVar.Graphics TypeInfo not found — FOV fallback only");

  g_resolved = r;
  return g_resolved;
}

}  // namespace sdk
