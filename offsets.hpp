#pragma once

#include <cstdint>
#include <string>

namespace sdk {

// Defaults from Il2CppDumper script.json / dump.cs (this wipe)
struct Offsets {
  // TypeInfo RVAs into GameAssembly.dll (calibrated from live scan on this build)
  uintptr_t BaseNetworkable_TypeInfo = 0x29BF3E0;
  uintptr_t BasePlayer_TypeInfo      = 0x29BF798;
  uintptr_t MainCamera_TypeInfo      = 0x29C02F8;

  // Il2CppClass
  uintptr_t static_fields = 0xB8;

  // BaseNetworkable static / EntityRealm / ListDictionary / BufferList
  uintptr_t clientEntities     = 0x0;
  uintptr_t entityList         = 0x10;
  uintptr_t listDict_vals      = 0x28;
  uintptr_t bufferList_count   = 0x10;
  uintptr_t bufferList_buffer  = 0x18;
  uintptr_t array_items        = 0x20;

  // Entity fields
  uintptr_t isDestroyed = 0x58;
  uintptr_t model       = 0x118;
  uintptr_t rootBone       = 0x20;
  uintptr_t headBone       = 0x28;
  uintptr_t boneTransforms = 0x48;  // Model.boneTransforms Transform[]
  uintptr_t boneNames      = 0x50;  // Model.boneNames string[]
  uintptr_t m_CachedPtr    = 0x10;

  // ConVar.Graphics static TypeInfo + _fov field
  uintptr_t Graphics_TypeInfo = 0x29BF4D0;
  uintptr_t graphics_fov      = 0x18;  // private static float _fov

  // BaseCombatEntity / BasePlayer
  uintptr_t health      = 0x20C;
  uintptr_t maxHealth   = 0x210;
  uintptr_t playerFlags = 0x5F8;
  uintptr_t userID      = 0x640;
  uintptr_t displayName = 0x650;

  // MainCamera static
  uintptr_t mainCamera          = 0x0;
  uintptr_t mainCameraTransform = 0x8;

  // Native Unity (version-sensitive)
  uintptr_t native_transform_pos  = 0x90;
  uintptr_t native_camera_matrix  = 0x2E4;
  uintptr_t world_to_camera_matrix = 0x2E4;  // Same as native_camera_matrix initially
  uintptr_t projection_matrix      = 0x324;  // Typical offset for projection matrix
  uintptr_t camera_component       = 0x30;   // Camera component offset in GameObject
};

struct EspConfig {
  bool enabled        = true;
  bool box            = true;
  bool skeleton       = true;
  bool name           = true;
  bool health         = true;
  bool distance       = true;
  bool show_sleepers  = false;
  bool show_npcs      = true;
  float max_distance  = 400.f;
  float min_distance  = 2.0f;   // hide local / stuck-on-camera
};

struct DebugConfig {
  bool verbose              = false;
  int  console_interval_ms  = 0;
};

struct AppConfig {
  Offsets offsets{};
  EspConfig esp{};
  DebugConfig debug{};
};

// In-memory runtime config (menu mutates esp toggles; offsets are compile-time defaults)
inline AppConfig g_cfg{};

}  // namespace sdk
