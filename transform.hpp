#pragma once

#include "sdk/math.hpp"

#include <cstdint>

namespace sdk {

struct TransformWorld {
  Vec3 position{};
  Quat rotation = Quat::Identity();
  bool ok = false;
};

// Unity managed Transform* → world position/rotation via TransformAccess hierarchy
TransformWorld ReadTransformWorld(uintptr_t managedTransform);

inline Vec3 ReadTransformPosition(uintptr_t managedTransform) {
  return ReadTransformWorld(managedTransform).position;
}

}  // namespace sdk
