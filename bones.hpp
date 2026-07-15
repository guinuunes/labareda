#pragma once

#include "sdk/math.hpp"

#include <array>
#include <cstdint>

namespace sdk {

// Logical bone slots for ESP skeleton
enum class BoneId : int {
  Pelvis = 0,
  Spine1,
  Spine2,
  Spine3,
  Spine4,
  Neck,
  Head,
  L_Clavicle,
  L_UpperArm,
  L_Forearm,
  L_Hand,
  R_Clavicle,
  R_UpperArm,
  R_Forearm,
  R_Hand,
  L_Hip,
  L_Knee,
  L_Foot,
  R_Hip,
  R_Knee,
  R_Foot,
  Count
};

inline constexpr int kBoneCount = static_cast<int>(BoneId::Count);

struct BoneData {
  std::array<Vec3, kBoneCount> world{};
  std::array<bool, kBoneCount> valid{};
  int valid_count = 0;

  bool Has(BoneId id) const { return valid[static_cast<int>(id)]; }
  Vec3 Get(BoneId id) const { return world[static_cast<int>(id)]; }

  Vec3 BestFeet() const {
    if (Has(BoneId::L_Foot) && Has(BoneId::R_Foot))
      return (Get(BoneId::L_Foot) + Get(BoneId::R_Foot)) * 0.5f;
    if (Has(BoneId::L_Foot))
      return Get(BoneId::L_Foot);
    if (Has(BoneId::R_Foot))
      return Get(BoneId::R_Foot);
    if (Has(BoneId::Pelvis))
      return Get(BoneId::Pelvis);
    return {};
  }

  Vec3 BestHead() const {
    if (Has(BoneId::Head))
      return Get(BoneId::Head);
    if (Has(BoneId::Neck))
      return Get(BoneId::Neck);
    return {};
  }
};

// Pairs for skeleton lines (parent -> child style connections)
struct BoneEdge {
  BoneId a;
  BoneId b;
};

inline constexpr BoneEdge kSkeletonEdges[] = {
    {BoneId::Pelvis, BoneId::Spine1},   {BoneId::Spine1, BoneId::Spine2},
    {BoneId::Spine2, BoneId::Spine3},   {BoneId::Spine3, BoneId::Spine4},
    {BoneId::Spine4, BoneId::Neck},     {BoneId::Neck, BoneId::Head},
    {BoneId::Neck, BoneId::L_Clavicle},  {BoneId::L_Clavicle, BoneId::L_UpperArm},
    {BoneId::L_UpperArm, BoneId::L_Forearm}, {BoneId::L_Forearm, BoneId::L_Hand},
    {BoneId::Neck, BoneId::R_Clavicle},  {BoneId::R_Clavicle, BoneId::R_UpperArm},
    {BoneId::R_UpperArm, BoneId::R_Forearm}, {BoneId::R_Forearm, BoneId::R_Hand},
    {BoneId::Pelvis, BoneId::L_Hip},     {BoneId::L_Hip, BoneId::L_Knee},
    {BoneId::L_Knee, BoneId::L_Foot},    {BoneId::Pelvis, BoneId::R_Hip},
    {BoneId::R_Hip, BoneId::R_Knee},     {BoneId::R_Knee, BoneId::R_Foot},
    // fallbacks if clavicle missing — upper arm from spine4/neck
    {BoneId::Spine4, BoneId::L_UpperArm}, {BoneId::Spine4, BoneId::R_UpperArm},
};

// Read Model.boneTransforms / boneNames from BaseEntity.model
BoneData ReadPlayerBones(uintptr_t entity);

}  // namespace sdk
