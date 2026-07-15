#include "core/camera.hpp"
#include "core/entity_loop.hpp"
#include "core/world_state.hpp"
#include "memory/process.hpp"
#include "render/esp.hpp"
#include "render/menu.hpp"
#include "render/overlay.hpp"
#include "sdk/offsets.hpp"
#include "sdk/player.hpp"
#include "sdk/typeinfo_resolve.hpp"
#include "util/log.hpp"
#include "util/strings.hpp"

#include "imgui.h"

#include <chrono>
#include <thread>
#include <windows.h>

namespace {

void MarkLocalPlayer(sdk::PlayerList& players, const sdk::Vec3& camPos) {
  if (players.empty())
    return;

  const bool camOk = camPos.IsSane() && !camPos.IsZero();
  size_t best = static_cast<size_t>(-1);
  float bestDist = 1e12f;

  for (size_t i = 0; i < players.size(); ++i) {
    auto& p = players[i];
    if (!p.position.IsSane()) {
      p.distance = 0.f;
      continue;
    }
    if (camOk) {
      p.distance = p.position.Distance(camPos);
      if (p.distance < bestDist) {
        bestDist = p.distance;
        best = i;
      }
    } else {
      p.distance = 0.f;
    }
  }

  if (camOk && best != static_cast<size_t>(-1) && bestDist < 4.0f)
    players[best].is_local = true;

  const float minD = sdk::g_cfg.esp.min_distance > 0.f ? sdk::g_cfg.esp.min_distance : 2.f;
  for (auto& p : players) {
    if (camOk && p.distance > 0.f && p.distance < minD)
      p.is_local = true;
  }
}

}  // namespace

int main() {
  // Abre console para ver logs de debug
  AllocConsole();
  FILE* f = nullptr;
  freopen_s(&f, "CONOUT$", "w", stdout);
  freopen_s(&f, "CONOUT$", "w", stderr);
  SetConsoleTitleA("rust_external - debug");

  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

  // Offsets / ESP defaults live in sdk::g_cfg (offsets.hpp) — no config file
  util::g_verbose = true;  // Ativa logs DBG para debug do drift

  render::Overlay overlay;
  core::WorldState world;
  bool overlay_ok = false;
  bool menu_open = false;
  bool typeinfo_ready = false;

  uintptr_t gameAssembly = 0;
  uintptr_t unityPlayerBase = 0;  // Para matriz imediata (zero delay)
  auto last_attach_try = std::chrono::steady_clock::now() - std::chrono::seconds(5);

  world.Start();

  while (true) {
    if (GetAsyncKeyState(VK_END) & 1)
      break;

    if (GetAsyncKeyState(VK_INSERT) & 1) {
      menu_open = !menu_open;
      if (overlay_ok)
        overlay.SetClickThrough(!menu_open);
    }

    if (!memory::g_proc.IsOpen() || !memory::g_proc.IsAlive()) {
      const auto now = std::chrono::steady_clock::now();
      if (now - last_attach_try > std::chrono::seconds(2)) {
        last_attach_try = now;
        world.SetGameAssembly(0);
        memory::g_proc.Close();
        gameAssembly = 0;
        typeinfo_ready = false;
        sdk::ResetTypeInfoCache();
        if (memory::g_proc.Attach(XSW(L"GameLauncher.exe"))) {
          memory::g_proc.RefreshModule(XSW(L"GameAssembly.dll"), gameAssembly);
        }
      }
    } else if (!gameAssembly) {
      memory::g_proc.RefreshModule(XSW(L"GameAssembly.dll"), gameAssembly);
    }
    
    // Atualiza UnityPlayer base para matriz imediata
    if (memory::g_proc.IsOpen() && !unityPlayerBase) {
      memory::g_proc.RefreshModule(XSW(L"UnityPlayer.dll"), unityPlayerBase);
    }

    if (memory::g_proc.IsOpen() && gameAssembly && !typeinfo_ready) {
      (void)sdk::ResolveTypeInfos(gameAssembly);
      typeinfo_ready = true;
    }

    // Publish GA only when typeinfo is ready so the worker can collect safely
    if (memory::g_proc.IsOpen() && gameAssembly && typeinfo_ready)
      world.SetGameAssembly(gameAssembly);
    else
      world.SetGameAssembly(0);

    if (!overlay_ok && memory::g_proc.IsOpen() && typeinfo_ready) {
      if (overlay.Create())
        overlay_ok = true;
      else
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    if (overlay_ok) {
      if (!overlay.PollMessages())
        break;
      overlay.SyncToGameWindow();
      if (overlay.BeginFrame()) {
        const ImGuiIO& io = ImGui::GetIO();
        const float sw = io.DisplaySize.x > 1.f ? io.DisplaySize.x : overlay.Width();
        const float sh = io.DisplaySize.y > 1.f ? io.DisplaySize.y : overlay.Height();

        // Atualiza tamanho de tela na worker thread para camera calculations
        static float last_reported_w = 0.f;
        static float last_reported_h = 0.f;
        if (std::abs(last_reported_w - sw) > 5.f || std::abs(last_reported_h - sh) > 5.f) {
          world.UpdateScreenSize(sw, sh);
          last_reported_w = sw;
          last_reported_h = sh;
        }

        core::WorldSnapshot snap = world.TakeSnapshot();

        if (memory::g_proc.IsOpen() && gameAssembly && typeinfo_ready) {
          // Camera já vem sincronizada no snapshot (coletada na mesma thread que players)
          if (snap.camera.valid) {
            // Garante que tamanho de tela está atualizado (pode ter slight delay da thread)
            snap.camera.screen_w = sw;
            snap.camera.screen_h = sh;
            
            // Log de sincronização para debug
            static uint64_t last_sync_log = 0;
            if (snap.frame_id - last_sync_log > 200) {
              LOG_DBG("SYNCED: cam_frame=%llu, players=%zu, screen=%.0fx%.0f", 
                     snap.camera.frame_id, snap.players.size(), sw, sh);
              last_sync_log = snap.frame_id;
            }
          }
          
          MarkLocalPlayer(snap.players, snap.camera.valid ? snap.camera.position : sdk::Vec3{});
        }

        // Usa camera do snapshot (já sincronizada com players na mesma thread) - ELIMINA DRIFT
        render::DrawEsp(snap.players, snap.camera);
        render::DrawMenu(&menu_open);
        overlay.SetClickThrough(!menu_open);
        overlay.EndFrame();
      }
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
  }

  // Stop RPM worker before tearing down process / D3D
  world.Stop();
  world.SetGameAssembly(0);

  if (overlay_ok)
    overlay.Shutdown();
  memory::g_proc.Close();
  return 0;
}
