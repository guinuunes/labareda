#pragma once

// Stub for ImGui::Hotkey dependency from modified widgets.cpp
class Hotkey {
public:
  int menuSwitchHotKey = 0x2D;  // VK_INSERT

  static Hotkey& hot() {
    static Hotkey inst;
    return inst;
  }
};
