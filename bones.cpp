#include "sdk/bones.hpp"

#include "memory/process.hpp"
#include "sdk/il2cpp.hpp"
#include "sdk/offsets.hpp"
#include "sdk/transform.hpp"

#include <cctype>
#include <string>
#include <unordered_map>
#include <mutex>

namespace sdk {
namespace {

std::string ToLower(std::string s) {
  for (char& c : s)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string BaseName(const std::string& raw) {
  const std::string n = ToLower(raw);
  const auto slash = n.find_last_of("/\\.");
  return slash == std::string::npos ? n : n.substr(slash + 1);
}

bool Has(const std::string& n, const char* part) {
  return n.find(part) != std::string::npos;
}

// Rust / Facepunch player bone names (and common variants)
BoneId ClassifyBone(const std::string& raw) {
  const std::string b = BaseName(raw);

  if (b == "head" || b == "b_head" || b == "bip01_head")
    return BoneId::Head;
  if (b == "neck" || b == "b_neck" || b == "bip01_neck")
    return BoneId::Neck;
  if (b == "pelvis" || b == "b_pelvis" || b == "bip01_pelvis" || b == "hip")
    return BoneId::Pelvis;

  if (b == "spine4" || b == "spine_4" || b == "b_spine3" || b == "spine03")
    return BoneId::Spine4;
  if (b == "spine3" || b == "spine_3" || b == "b_spine2" || b == "spine02")
    return BoneId::Spine3;
  if (b == "spine2" || b == "spine_2" || b == "b_spine1" || b == "spine01")
    return BoneId::Spine2;
  if (b == "spine1" || b == "spine_1" || b == "b_spine" || b == "spine" || b == "spine0")
    return BoneId::Spine1;

  // legs
  if (b == "l_hip" || b == "l_thigh" || b == "leftupleg" || b == "l_upleg" || b == "leftthigh")
    return BoneId::L_Hip;
  if (b == "r_hip" || b == "r_thigh" || b == "rightupleg" || b == "r_upleg" || b == "rightthigh")
    return BoneId::R_Hip;
  if (b == "l_knee" || b == "l_calf" || b == "leftleg" || b == "l_leg" || b == "leftshin")
    return BoneId::L_Knee;
  if (b == "r_knee" || b == "r_calf" || b == "rightleg" || b == "r_leg" || b == "rightshin")
    return BoneId::R_Knee;
  if (b == "l_foot" || b == "leftfoot" || b == "l_toe0" || b == "l_toe")
    return BoneId::L_Foot;
  if (b == "r_foot" || b == "rightfoot" || b == "r_toe0" || b == "r_toe")
    return BoneId::R_Foot;

  // arms
  if (b == "l_clavicle" || b == "l_shoulder" || b == "leftshoulder")
    return BoneId::L_Clavicle;
  if (b == "r_clavicle" || b == "r_shoulder" || b == "rightshoulder")
    return BoneId::R_Clavicle;
  if (b == "l_upperarm" || b == "l_arm" || b == "leftarm" || b == "leftupperarm")
    return BoneId::L_UpperArm;
  if (b == "r_upperarm" || b == "r_arm" || b == "rightarm" || b == "rightupperarm")
    return BoneId::R_UpperArm;
  if (b == "l_forearm" || b == "l_fore_arm" || b == "leftforearm" || b == "l_lowerarm")
    return BoneId::L_Forearm;
  if (b == "r_forearm" || b == "r_fore_arm" || b == "rightforearm" || b == "r_lowerarm")
    return BoneId::R_Forearm;
  if (b == "l_hand" || b == "lefthand")
    return BoneId::L_Hand;
  if (b == "r_hand" || b == "righthand")
    return BoneId::R_Hand;

  // fuzzy contains (order matters — more specific first)
  if (Has(b, "head") && !Has(b, "jaw") && !Has(b, "eye") && !Has(b, "hair"))
    return BoneId::Head;
  if (Has(b, "neck"))
    return BoneId::Neck;
  if (Has(b, "pelvis"))
    return BoneId::Pelvis;

  const bool left = b.rfind('l', 0) == 0 || Has(b, "left") || Has(b, "l_");
  const bool right = b.rfind('r', 0) == 0 || Has(b, "right") || Has(b, "r_");

  if (left && (Has(b, "foot") || Has(b, "toe")))
    return BoneId::L_Foot;
  if (right && (Has(b, "foot") || Has(b, "toe")))
    return BoneId::R_Foot;
  if (left && (Has(b, "knee") || Has(b, "calf")))
    return BoneId::L_Knee;
  if (right && (Has(b, "knee") || Has(b, "calf")))
    return BoneId::R_Knee;
  if (left && (Has(b, "thigh") || Has(b, "hip") || Has(b, "upleg")))
    return BoneId::L_Hip;
  if (right && (Has(b, "thigh") || Has(b, "hip") || Has(b, "upleg")))
    return BoneId::R_Hip;
  if (left && (Has(b, "clavicle") || Has(b, "collar")))
    return BoneId::L_Clavicle;
  if (right && (Has(b, "clavicle") || Has(b, "collar")))
    return BoneId::R_Clavicle;
  if (left && (Has(b, "upperarm") || Has(b, "uparm")))
    return BoneId::L_UpperArm;
  if (right && (Has(b, "upperarm") || Has(b, "uparm")))
    return BoneId::R_UpperArm;
  if (left && (Has(b, "forearm") || Has(b, "lowerarm")))
    return BoneId::L_Forearm;
  if (right && (Has(b, "forearm") || Has(b, "lowerarm")))
    return BoneId::R_Forearm;
  if (left && Has(b, "hand") && !Has(b, "prop"))
    return BoneId::L_Hand;
  if (right && Has(b, "hand") && !Has(b, "prop"))
    return BoneId::R_Hand;

  if (Has(b, "spine4") || Has(b, "spine_4"))
    return BoneId::Spine4;
  if (Has(b, "spine3") || Has(b, "spine_3"))
    return BoneId::Spine3;
  if (Has(b, "spine2") || Has(b, "spine_2"))
    return BoneId::Spine2;
  if (Has(b, "spine1") || Has(b, "spine_1") || b == "spine")
    return BoneId::Spine1;

  return BoneId::Count;
}

}  // namespace

struct CachedBoneIndices {
  int indices[kBoneCount];
};

std::unordered_map<uintptr_t, CachedBoneIndices> g_boneCache;
std::mutex g_boneCacheMutex;

BoneData ReadPlayerBones(uintptr_t entity) {
  BoneData out{};
  if (!memory::Process::IsLikelyUserPtr(entity))
    return out;

  const auto& o = g_cfg.offsets;
  const uintptr_t model = memory::g_proc.Read<uintptr_t>(entity + o.model);
  if (!memory::Process::IsLikelyUserPtr(model))
    return out;

  auto setBone = [&](BoneId id, const Vec3& p) {
    if (id == BoneId::Count || !p.IsSane())
      return;
    const int idx = static_cast<int>(id);
    if (!out.valid[idx])
      out.valid_count++;
    out.world[idx] = p;
    out.valid[idx] = true;
  };

  // Field fallbacks
  {
    const uintptr_t headTf = memory::g_proc.Read<uintptr_t>(model + o.headBone);
    const uintptr_t rootTf = memory::g_proc.Read<uintptr_t>(model + o.rootBone);
    if (memory::Process::IsLikelyUserPtr(headTf))
      setBone(BoneId::Head, ReadTransformPosition(headTf));
    if (memory::Process::IsLikelyUserPtr(rootTf))
      setBone(BoneId::Pelvis, ReadTransformPosition(rootTf));
  }

  const uintptr_t transformsArr = memory::g_proc.Read<uintptr_t>(model + o.boneTransforms);
  if (!memory::Process::IsLikelyUserPtr(transformsArr))
    return out;

  const int32_t count = memory::g_proc.Read<int32_t>(transformsArr + 0x18);
  if (count <= 0 || count > 256)
    return out;

  // Try to lookup from cache
  CachedBoneIndices cached{};
  bool found = false;
  {
    std::lock_guard<std::mutex> lock(g_boneCacheMutex);
    auto it = g_boneCache.find(transformsArr);
    if (it != g_boneCache.end()) {
      cached = it->second;
      found = true;
    }
  }

  if (found) {
    // Fast path: read only the cached bone transforms
    for (int b = 0; b < kBoneCount; ++b) {
      const int idx = cached.indices[b];
      if (idx < 0 || idx >= count)
        continue;

      const uintptr_t tf = memory::g_proc.Read<uintptr_t>(
          transformsArr + o.array_items + static_cast<uintptr_t>(idx) * 8ull);
      if (memory::Process::IsLikelyUserPtr(tf)) {
        setBone(static_cast<BoneId>(b), ReadTransformPosition(tf));
      }
    }
    return out;
  }

  // Slow path: resolve bone names once and populate the cache
  const uintptr_t namesArr = memory::g_proc.Read<uintptr_t>(model + o.boneNames);
  const int32_t nameCount =
      memory::Process::IsLikelyUserPtr(namesArr) ? memory::g_proc.Read<int32_t>(namesArr + 0x18) : 0;

  // Initialize cached indices with -1
  for (int b = 0; b < kBoneCount; ++b) {
    cached.indices[b] = -1;
  }

  for (int i = 0; i < count; ++i) {
    const uintptr_t tf = memory::g_proc.Read<uintptr_t>(
        transformsArr + o.array_items + static_cast<uintptr_t>(i) * 8ull);
    if (!memory::Process::IsLikelyUserPtr(tf))
      continue;

    std::string bname;
    if (i < nameCount) {
      const uintptr_t sp = memory::g_proc.Read<uintptr_t>(
          namesArr + o.array_items + static_cast<uintptr_t>(i) * 8ull);
      bname = ReadIl2CppString(sp);
    }
    if (bname.empty())
      continue;

    const BoneId id = ClassifyBone(bname);
    if (id == BoneId::Count)
      continue;

    cached.indices[static_cast<int>(id)] = i;
    setBone(id, ReadTransformPosition(tf));
  }

  // Add to cache
  {
    std::lock_guard<std::mutex> lock(g_boneCacheMutex);
    if (g_boneCache.size() > 500) {
      g_boneCache.clear();
    }
    g_boneCache[transformsArr] = cached;
  }

  return out;
}

}  // namespace sdk
