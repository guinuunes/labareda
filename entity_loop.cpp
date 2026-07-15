#include "core/entity_loop.hpp"

#include "memory/process.hpp"
#include "sdk/bones.hpp"
#include "sdk/il2cpp.hpp"
#include "sdk/offsets.hpp"
#include "sdk/transform.hpp"
#include "sdk/typeinfo_resolve.hpp"
#include "util/log.hpp"

namespace core {
namespace {
// nothing
}  // namespace

bool CollectPlayers(uintptr_t gameAssembly, sdk::PlayerList& out, EntityLoopStats* stats) {
  out.clear();
  EntityLoopStats local{};
  EntityLoopStats& st = stats ? *stats : local;
  st = {};

  const auto& o = sdk::g_cfg.offsets;
  if (!gameAssembly) {
    st.fail_step = "gameAssembly";
    return false;
  }

  const auto& ti = sdk::ResolveTypeInfos(gameAssembly);
  st.type_info = ti.base_networkable;
  if (!memory::Process::IsLikelyUserPtr(st.type_info)) {
    st.fail_step = "BaseNetworkable_TypeInfo";
    return false;
  }

  st.static_fields = sdk::ReadStaticFields(st.type_info);
  if (!memory::Process::IsLikelyUserPtr(st.static_fields)) {
    st.fail_step = "static_fields";
    return false;
  }

  st.client_entities =
      memory::g_proc.Read<uintptr_t>(st.static_fields + o.clientEntities);
  if (!memory::Process::IsLikelyUserPtr(st.client_entities)) {
    st.fail_step = "clientEntities";
    return false;
  }

  st.entity_list = memory::g_proc.Read<uintptr_t>(st.client_entities + o.entityList);
  if (!memory::Process::IsLikelyUserPtr(st.entity_list)) {
    st.fail_step = "entityList";
    return false;
  }

  st.vals = memory::g_proc.Read<uintptr_t>(st.entity_list + o.listDict_vals);
  if (!memory::Process::IsLikelyUserPtr(st.vals)) {
    st.fail_step = "vals";
    return false;
  }

  st.entity_count = memory::g_proc.Read<int32_t>(st.vals + o.bufferList_count);
  const uintptr_t buffer = memory::g_proc.Read<uintptr_t>(st.vals + o.bufferList_buffer);
  if (st.entity_count < 0 || st.entity_count > 100000) {
    st.fail_step = "count";
    return false;
  }
  if (!memory::Process::IsLikelyUserPtr(buffer)) {
    st.fail_step = "buffer";
    return false;
  }

  const uintptr_t bpType = ti.base_player;

  out.reserve(64);
  for (int i = 0; i < st.entity_count; ++i) {
    const uintptr_t ent =
        memory::g_proc.Read<uintptr_t>(buffer + o.array_items + static_cast<uintptr_t>(i) * 8ull);
    if (!memory::Process::IsLikelyUserPtr(ent))
      continue;

    if (memory::g_proc.Read<bool>(ent + o.isDestroyed))
      continue;

    // Prefer exact BasePlayer hierarchy match; if TypeInfo null, skip filter conservatively
    if (memory::Process::IsLikelyUserPtr(bpType)) {
      if (!sdk::IsA(ent, bpType))
        continue;
    } else {
      continue;
    }

    sdk::PlayerInfo p{};
    p.address = ent;
    p.health = memory::g_proc.Read<float>(ent + o.health);
    p.max_health = memory::g_proc.Read<float>(ent + o.maxHealth);
    p.flags = memory::g_proc.Read<int32_t>(ent + o.playerFlags);
    p.user_id = memory::g_proc.Read<uint64_t>(ent + o.userID);

    const uintptr_t namePtr = memory::g_proc.Read<uintptr_t>(ent + o.displayName);
    p.name = sdk::ReadIl2CppString(namePtr);
    if (p.name.empty())
      p.name = "player";

    p.bones = sdk::ReadPlayerBones(ent);
    p.position = p.bones.BestFeet();
    if (!p.position.IsSane() || p.position.IsZero()) {
      // last resort: model root field
      const uintptr_t model = memory::g_proc.Read<uintptr_t>(ent + o.model);
      if (memory::Process::IsLikelyUserPtr(model)) {
        const uintptr_t root = memory::g_proc.Read<uintptr_t>(model + o.rootBone);
        p.position = sdk::ReadTransformPosition(root);
      }
    }
    p.head_position = p.bones.BestHead();
    if (!p.head_position.IsSane())
      p.head_position = p.position + sdk::Vec3{0.f, 1.75f, 0.f};

    if (!p.position.IsSane() || p.position.IsZero())
      continue;

    p.is_npc = false;

    if (!sdk::g_cfg.esp.show_sleepers && p.IsSleeping())
      continue;

    out.push_back(std::move(p));
  }

  st.player_count = static_cast<int>(out.size());
  st.ok = true;
  return true;
}

}  // namespace core
