#pragma once

#include "sdk/player.hpp"

#include <cstdint>

namespace core {

struct EntityLoopStats {
  uintptr_t type_info = 0;
  uintptr_t static_fields = 0;
  uintptr_t client_entities = 0;
  uintptr_t entity_list = 0;
  uintptr_t vals = 0;
  int entity_count = 0;
  int player_count = 0;
  bool ok = false;
  const char* fail_step = nullptr;
};

// Snapshot players from BaseNetworkable.clientEntities
bool CollectPlayers(uintptr_t gameAssembly, sdk::PlayerList& out, EntityLoopStats* stats = nullptr);

}  // namespace core
