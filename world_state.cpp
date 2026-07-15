#include "core/world_state.hpp"

#include "memory/process.hpp"
#include "util/log.hpp"

#include <chrono>

namespace core {

void WorldState::Start() {
  if (run_.exchange(true, std::memory_order_acq_rel))
    return;
  worker_ = std::thread([this] { WorkerLoop(); });
}

void WorldState::Stop() {
  if (!run_.exchange(false, std::memory_order_acq_rel)) {
    if (worker_.joinable())
      worker_.join();
    return;
  }
  if (worker_.joinable())
    worker_.join();
}

WorldSnapshot WorldState::TakeSnapshot() const {
  std::lock_guard<std::mutex> lock(mu_);
  return published_;
}

void WorldState::WorkerLoop() {
  using namespace std::chrono_literals;

  while (run_.load(std::memory_order_acquire)) {
    const uintptr_t ga = game_assembly_.load(std::memory_order_acquire);
    if (!ga || !memory::g_proc.IsOpen() || !memory::g_proc.IsAlive()) {
      std::this_thread::sleep_for(20ms);
      continue;
    }

    WorldSnapshot next{};
    next.frame_id = next_frame_id_++;
    
    // Pega tamanho de tela atualizado (thread-safe)
    float screen_w, screen_h;
    {
      std::lock_guard<std::mutex> lock(mu_);
      screen_w = screen_width_;
      screen_h = screen_height_;
    }
    
    // COLETA CAMERA E PLAYERS NA MESMA THREAD/TIMING - ELIMINA DRIFT
    if (!core::UpdateCamera(ga, screen_w, screen_h, next.camera)) {
      next.camera.valid = false;
    }
    
    CollectPlayers(ga, next.players, &next.stats);
    
    // Log de debug para sincronização
    static uint64_t last_sync_log = 0;
    if (next.frame_id - last_sync_log > 100) {
      if (next.camera.valid && !next.players.empty()) {
        LOG_DBG("thread sync: cam_frame=%llu, players=%zu, pos=(%.1f,%.1f,%.1f)", 
               next.camera.frame_id, next.players.size(),
               next.camera.position.x, next.camera.position.y, next.camera.position.z);
      }
      last_sync_log = next.frame_id;
    }

    {
      std::lock_guard<std::mutex> lock(mu_);
      published_ = std::move(next);
    }

    // Yield a bit so we don't spin 100% when collect is cheap; still high rate
    std::this_thread::sleep_for(1ms);
  }
}

}  // namespace core
