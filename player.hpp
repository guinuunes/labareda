#pragma once

#include "bones.hpp"
#include "math.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace sdk {

enum PlayerFlags : int32_t {
  PF_Unused1            = 1,
  PF_Unused2            = 2,
  PF_IsAdmin            = 4,
  PF_ReceivingSnapshot  = 8,
  PF_Sleeping           = 16,
  PF_Spectating         = 32,
  PF_Wounded            = 64,
  PF_IsDeveloper        = 128,
  PF_Connected          = 256,
  PF_ThirdPerson        = 1024,
  PF_EyesViewmode       = 2048,
  PF_ChatMute           = 4096,
  PF_NoSprint           = 8192,
  PF_Aiming             = 16384,
  PF_DisplaySash        = 32768,
  PF_Relaxed            = 65536,
  PF_SafeZone           = 131072,
};

struct PlayerInfo {
  uintptr_t address = 0;
  std::string name;
  uint64_t user_id = 0;
  Vec3 position{};
  Vec3 head_position{};
  BoneData bones{};
  float health = 0.f;
  float max_health = 100.f;
  int32_t flags = 0;
  float distance = 0.f;
  bool is_npc = false;
  bool is_local = false;

  bool IsSleeping() const { return (flags & PF_Sleeping) != 0; }
  bool IsWounded()  const { return (flags & PF_Wounded)  != 0; }
  bool IsConnected() const { return (flags & PF_Connected) != 0; }
};

using PlayerList = std::vector<PlayerInfo>;

}  // namespace sdk
