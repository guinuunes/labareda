#pragma once

#include "sdk/math.hpp"

#include <cstdint>

namespace core {

struct CameraFrame {
  sdk::Vec3 position{};
  sdk::Vec3 forward{0.f, 0.f, 1.f};
  sdk::Vec3 right{1.f, 0.f, 0.f};
  sdk::Vec3 up{0.f, 1.f, 0.f};
  float view_proj[16]{};
  float fov = 70.f;
  float screen_w = 0.f;
  float screen_h = 0.f;
  bool valid = false;
  bool fov_from_game = false;
  uint64_t frame_id = 0;
  float lerp_factor = 1.0f;  // 1.0 = sem suavização, <1.0 = suavizado
};

// screenW/H must match the draw surface (ImGui DisplaySize)
bool UpdateCamera(uintptr_t gameAssembly, float screenW, float screenH, CameraFrame& out);

// Interpolação entre dois frames de câmera
CameraFrame LerpCamera(const CameraFrame& a, const CameraFrame& b, float t);

// Verifica se a matriz VP parece válida
bool IsViewProjValid(const float vp[16]);

// Funções para matriz imediata (zero delay) baseadas na outra base
bool TryReadImmediateViewMatrix(uintptr_t unityPlayerBase, float out_matrix[16]);
bool TryReadImmediateViewMatrixAlt(uintptr_t unityPlayerBase, float out_matrix[16]);

// Matriz global atualizada no ESP loop (extern no .cpp)
extern float g_immediate_view_proj[16];

}  // namespace core
