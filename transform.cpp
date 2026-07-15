#include "sdk/transform.hpp"

#include "memory/process.hpp"
#include "sdk/offsets.hpp"

#include <cmath>

namespace sdk {
namespace {

// Unity TransformAccess local TRS entry (48 bytes)
struct alignas(16) Trs48 {
  float t[3];
  float tp;
  float q[4];  // x y z w
  float s[3];
  float sp;
};
static_assert(sizeof(Trs48) == 0x30, "TRS size");

Vec3 QuatRotate(const float q[4], Vec3 v) {
  // q = (x,y,z,w)
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  const float tx = 2.f * (y * v.z - z * v.y);
  const float ty = 2.f * (z * v.x - x * v.z);
  const float tz = 2.f * (x * v.y - y * v.x);
  return {
      v.x + w * tx + (y * tz - z * ty),
      v.y + w * ty + (z * tx - x * tz),
      v.z + w * tz + (x * ty - y * tx),
  };
}

Quat QuatMul(const float a[4], const Quat& b) {
  // a * b
  return {
      a[3] * b.x + a[0] * b.w + a[1] * b.z - a[2] * b.y,
      a[3] * b.y - a[0] * b.z + a[1] * b.w + a[2] * b.x,
      a[3] * b.z + a[0] * b.y - a[1] * b.x + a[2] * b.w,
      a[3] * b.w - a[0] * b.x - a[1] * b.y - a[2] * b.z,
  };
}

// Battle-tested parent walk (same as UC SIMD, scalar form)
bool ResolveTransformInternal(uintptr_t native, TransformWorld& out) {
  if (!memory::Process::IsLikelyUserPtr(native))
    return false;

  const uintptr_t access = memory::g_proc.Read<uintptr_t>(native + 0x38);
  const int32_t index = memory::g_proc.Read<int32_t>(native + 0x40);
  if (!memory::Process::IsLikelyUserPtr(access) || index < 0)
    return false;

  // Some Unity versions put the data pointer one level deeper
  uintptr_t data = access;
  uintptr_t arr = memory::g_proc.Read<uintptr_t>(data + 0x18);
  uintptr_t indices = memory::g_proc.Read<uintptr_t>(data + 0x20);

  // Fallback: access might be TransformAccessReadOnly { data*, index } packed
  // or data is at access+0x0 already. Try alt offsets if needed.
  if (!memory::Process::IsLikelyUserPtr(arr) || !memory::Process::IsLikelyUserPtr(indices)) {
    // try access as pointer to TransformData at +0x0
    data = memory::g_proc.Read<uintptr_t>(access);
    if (memory::Process::IsLikelyUserPtr(data)) {
      arr = memory::g_proc.Read<uintptr_t>(data + 0x18);
      indices = memory::g_proc.Read<uintptr_t>(data + 0x20);
    }
  }
  if (!memory::Process::IsLikelyUserPtr(arr) || !memory::Process::IsLikelyUserPtr(indices))
    return false;

  Trs48 local{};
  if (!memory::g_proc.Read(arr + static_cast<uintptr_t>(index) * 0x30u, local))
    return false;

  Vec3 pos{local.t[0], local.t[1], local.t[2]};
  Quat rot{local.q[0], local.q[1], local.q[2], local.q[3]};

  int32_t pIndex = memory::g_proc.Read<int32_t>(indices + static_cast<uintptr_t>(index) * 4u);
  int safety = 0;
  while (pIndex >= 0 && safety++ < 80) {
    Trs48 p{};
    if (!memory::g_proc.Read(arr + static_cast<uintptr_t>(pIndex) * 0x30u, p))
      break;

    Vec3 ps{p.s[0], p.s[1], p.s[2]};
    if (std::fabs(ps.x) < 1e-8f && std::fabs(ps.y) < 1e-8f && std::fabs(ps.z) < 1e-8f)
      ps = {1.f, 1.f, 1.f};

    // world = R_parent * (S_parent * local) + T_parent
    const Vec3 scaled{pos.x * ps.x, pos.y * ps.y, pos.z * ps.z};
    pos = QuatRotate(p.q, scaled) + Vec3{p.t[0], p.t[1], p.t[2]};
    rot = QuatMul(p.q, rot);

    pIndex = memory::g_proc.Read<int32_t>(indices + static_cast<uintptr_t>(pIndex) * 4u);
  }

  out.position = pos;
  out.rotation = rot;
  out.ok = pos.IsSane();
  return out.ok;
}

// Alternate: world matrix array (stride 0x40) — used on some Unity builds
bool ResolveTransformMatrix(uintptr_t native, TransformWorld& out) {
  if (!memory::Process::IsLikelyUserPtr(native))
    return false;

  const uintptr_t access = memory::g_proc.Read<uintptr_t>(native + 0x38);
  const int32_t index = memory::g_proc.Read<int32_t>(native + 0x40);
  if (!memory::Process::IsLikelyUserPtr(access) || index < 0)
    return false;

  uintptr_t arr = memory::g_proc.Read<uintptr_t>(access + 0x18);
  if (!memory::Process::IsLikelyUserPtr(arr))
    return false;

  // Column-major Matrix4x4: translation at m[12], m[13], m[14]
  float m[16]{};
  if (!memory::g_proc.ReadRaw(arr + static_cast<uintptr_t>(index) * 0x40u, m, sizeof(m)))
    return false;

  // Heuristic: if last row is ~0,0,0,1 it looks like a matrix
  if (std::fabs(m[15] - 1.f) > 0.1f && std::fabs(m[15]) > 0.1f)
    return false;

  Vec3 pos{m[12], m[13], m[14]};
  if (!pos.IsSane() || pos.IsZero()) {
    // try row-major translation
    pos = {m[3], m[7], m[11]};
  }
  if (!pos.IsSane())
    return false;

  // rotation from matrix basis columns
  Vec3 right{m[0], m[1], m[2]};
  Vec3 up{m[4], m[5], m[6]};
  Vec3 fwd{m[8], m[9], m[10]};
  if (right.Length() < 0.5f || fwd.Length() < 0.5f)
    return false;

  // Build quat from basis (simplified — store basis via look)
  // Convert rotation matrix to quat
  const float r11 = m[0], r12 = m[4], r13 = m[8];
  const float r21 = m[1], r22 = m[5], r23 = m[9];
  const float r31 = m[2], r32 = m[6], r33 = m[10];
  Quat q{};
  const float trace = r11 + r22 + r33;
  if (trace > 0.f) {
    float s = std::sqrt(trace + 1.f) * 2.f;
    q.w = 0.25f * s;
    q.x = (r32 - r23) / s;
    q.y = (r13 - r31) / s;
    q.z = (r21 - r12) / s;
  } else {
    q = Quat::Identity();
  }

  out.position = pos;
  out.rotation = q;
  out.ok = true;
  return true;
}

}  // namespace

TransformWorld ReadTransformWorld(uintptr_t managedTransform) {
  TransformWorld out{};
  if (!memory::Process::IsLikelyUserPtr(managedTransform))
    return out;

  const uintptr_t native =
      memory::g_proc.Read<uintptr_t>(managedTransform + g_cfg.offsets.m_CachedPtr);
  if (!memory::Process::IsLikelyUserPtr(native))
    return out;

  // Prefer classic TRS hierarchy (most Unity IL2CPP)
  if (ResolveTransformInternal(native, out) && out.ok)
    return out;

  // Fallback matrix path
  ResolveTransformMatrix(native, out);
  return out;
}

}  // namespace sdk
