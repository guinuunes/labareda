#pragma once

#include "core/camera.hpp"
#include "sdk/player.hpp"

namespace render {

void DrawEsp(const sdk::PlayerList& players, const core::CameraFrame& cam);

}  // namespace render
