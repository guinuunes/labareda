#pragma once

#include "core/camera.hpp"
#include "core/entity_loop.hpp"
#include "sdk/player.hpp"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>

namespace core {

struct WorldSnapshot {
  sdk::PlayerList players;
  EntityLoopStats stats{};
  core::CameraFrame camera{};  // Camera sincronizada com os players
  uint64_t frame_id = 0;
};

// Producer/consumer hub: worker collects world data, render takes a copy.
class WorldState {
public:
  WorldState() = default;
  ~WorldState() { Stop(); }

  WorldState(const WorldState&) = delete;
  WorldState& operator=(const WorldState&) = delete;

  void Start();
  void Stop();
  bool Running() const { return run_.load(std::memory_order_acquire); }

  void SetGameAssembly(uintptr_t ga) { game_assembly_.store(ga, std::memory_order_release); }
  uintptr_t GameAssembly() const { return game_assembly_.load(std::memory_order_acquire); }
  
  // Atualiza tamanho de tela para camera calculations na worker thread
  void UpdateScreenSize(float width, float height) {
    std::lock_guard<std::mutex> lock(mu_);
    screen_width_ = width;
    screen_height_ = height;
  }

  // Short lock: copy published snapshot for the render thread
  WorldSnapshot TakeSnapshot() const;

private:
  void WorkerLoop();

  std::thread worker_;
  std::atomic<bool> run_{false};
  std::atomic<uintptr_t> game_assembly_{0};

  mutable std::mutex mu_;
  WorldSnapshot published_{};
  float screen_width_ = 1920.f;
  float screen_height_ = 1080.f;
  uint64_t next_frame_id_ = 1;
};

}  // namespace core
