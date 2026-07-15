#include "render/menu.hpp"

#include "sdk/offsets.hpp"
#include "window/window.hpp"

#include "imgui.h"

#include <algorithm>
#include <cstdio>

namespace render {
namespace {

void ApplyMenuStyleOnce() {
  static bool done = false;
  if (done)
    return;
  done = true;

  ImGuiStyle& s = ImGui::GetStyle();
  s.WindowRounding = 8.f;
  s.ChildRounding = 6.f;
  s.FrameRounding = 4.f;
  s.TabRounding = 4.f;
  s.GrabRounding = 3.f;
  s.ScrollbarRounding = 6.f;
  s.WindowPadding = ImVec2(12.f, 12.f);
  s.FramePadding = ImVec2(8.f, 4.f);
  s.ItemSpacing = ImVec2(8.f, 6.f);
  s.ItemInnerSpacing = ImVec2(6.f, 4.f);
  s.ScrollbarSize = 12.f;

  ImVec4 accent = Overlay::rocketColor.Value;
  ImVec4* c = s.Colors;
  c[ImGuiCol_CheckMark] = accent;
  c[ImGuiCol_SliderGrab] = accent;
  c[ImGuiCol_SliderGrabActive] = ImVec4(accent.x * 1.1f, accent.y * 1.1f, accent.z * 1.1f, 1.f);
  c[ImGuiCol_Tab] = ImVec4(0.14f, 0.16f, 0.20f, 1.f);
  c[ImGuiCol_TabHovered] = ImVec4(accent.x * 0.55f, accent.y * 0.55f, accent.z * 0.55f, 1.f);
  c[ImGuiCol_TabActive] = ImVec4(accent.x * 0.70f, accent.y * 0.70f, accent.z * 0.70f, 1.f);
  c[ImGuiCol_TabUnfocused] = ImVec4(0.12f, 0.13f, 0.16f, 1.f);
  c[ImGuiCol_TabUnfocusedActive] = ImVec4(0.18f, 0.20f, 0.26f, 1.f);
  c[ImGuiCol_Header] = ImVec4(accent.x * 0.35f, accent.y * 0.35f, accent.z * 0.35f, 0.55f);
  c[ImGuiCol_HeaderHovered] = ImVec4(accent.x * 0.45f, accent.y * 0.45f, accent.z * 0.45f, 0.75f);
  c[ImGuiCol_HeaderActive] = ImVec4(accent.x * 0.55f, accent.y * 0.55f, accent.z * 0.55f, 0.90f);
  c[ImGuiCol_Button] = ImVec4(0.16f, 0.18f, 0.22f, 1.f);
  c[ImGuiCol_ButtonHovered] = ImVec4(accent.x * 0.40f, accent.y * 0.40f, accent.z * 0.40f, 1.f);
  c[ImGuiCol_ButtonActive] = ImVec4(accent.x * 0.55f, accent.y * 0.55f, accent.z * 0.55f, 1.f);
  c[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.13f, 0.16f, 1.f);
  c[ImGuiCol_FrameBgHovered] = ImVec4(0.16f, 0.18f, 0.22f, 1.f);
  c[ImGuiCol_FrameBgActive] = ImVec4(0.18f, 0.20f, 0.26f, 1.f);
  c[ImGuiCol_TitleBg] = ImVec4(0.08f, 0.09f, 0.11f, 1.f);
  c[ImGuiCol_TitleBgActive] = ImVec4(0.10f, 0.12f, 0.16f, 1.f);
  c[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.08f, 0.10f, 0.96f);
  c[ImGuiCol_ChildBg] = ImVec4(0.09f, 0.10f, 0.12f, 0.60f);
  c[ImGuiCol_Border] = ImVec4(0.22f, 0.25f, 0.32f, 0.60f);
}

void DrawPlayersSubtab() {
  auto& esp = sdk::g_cfg.esp;

  ImGui::Checkbox("ESP enabled", &esp.enabled);
  ImGui::Separator();

  ImGui::Checkbox("Box", &esp.box);
  ImGui::Checkbox("Skeleton", &esp.skeleton);
  ImGui::Checkbox("Name", &esp.name);
  ImGui::Checkbox("Health bar", &esp.health);
  ImGui::Checkbox("Distance", &esp.distance);

  ImGui::Separator();
  ImGui::Checkbox("Show sleepers", &esp.show_sleepers);
  ImGui::Checkbox("Show NPCs", &esp.show_npcs);

  ImGui::Separator();
  ImGui::SliderFloat("Max distance", &esp.max_distance, 50.f, 1000.f, "%.0f m");
  ImGui::SliderFloat("Min distance", &esp.min_distance, 0.5f, 10.f, "%.1f m");
}

void DrawCratesSubtab() {
  ImGui::TextDisabled("Crate ESP");
  ImGui::Spacing();
  ImGui::TextWrapped("Placeholder — crate / loot ESP will land here later.");
  ImGui::Spacing();

  ImGui::BeginDisabled();
  static bool crate_enabled = false;
  static bool crate_name = true;
  static bool crate_distance = true;
  static float crate_max = 200.f;
  ImGui::Checkbox("Enable crates", &crate_enabled);
  ImGui::Checkbox("Name", &crate_name);
  ImGui::Checkbox("Distance", &crate_distance);
  ImGui::SliderFloat("Max distance", &crate_max, 50.f, 500.f, "%.0f m");
  ImGui::EndDisabled();

  ImGui::Spacing();
  ImGui::TextDisabled("coming soon");
}

}  // namespace

void DrawMenu(bool* open) {
  if (!open || !*open)
    return;

  ApplyMenuStyleOnce();

  const ImGuiIO& io = ImGui::GetIO();
  const ImVec2 ds = io.DisplaySize;
  ImVec2 sz(ds.x * 0.30f, ds.y * 0.40f);
  sz.x = (std::max)(420.f, (std::min)(sz.x, 720.f));
  sz.y = (std::max)(340.f, (std::min)(sz.y, 560.f));
  if (ds.x > 1.f && ds.y > 1.f) {
    sz.x = (std::min)(sz.x, ds.x * 0.92f);
    sz.y = (std::min)(sz.y, ds.y * 0.90f);
  }

  ImGui::SetNextWindowSize(sz, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSizeConstraints(ImVec2(400.f, 300.f), ImVec2(900.f, 700.f));

  if (!ImGui::Begin("rust external", open, ImGuiWindowFlags_NoCollapse)) {
    ImGui::End();
    return;
  }

  if (ImGui::BeginTabBar("##main_tabs", ImGuiTabBarFlags_FittingPolicyScroll)) {
    if (ImGui::BeginTabItem("ESP")) {
      if (ImGui::BeginTabBar("##esp_sub", ImGuiTabBarFlags_FittingPolicyScroll)) {
        if (ImGui::BeginTabItem("Players")) {
          ImGui::BeginChild("##esp_players_body", ImVec2(0.f, -28.f), true,
                            ImGuiWindowFlags_AlwaysUseWindowPadding);
          DrawPlayersSubtab();
          ImGui::EndChild();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Crates")) {
          ImGui::BeginChild("##esp_crates_body", ImVec2(0.f, -28.f), true,
                            ImGuiWindowFlags_AlwaysUseWindowPadding);
          DrawCratesSubtab();
          ImGui::EndChild();
          ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
      }
      ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
  }

  const float fps = io.Framerate > 0.f ? io.Framerate : (io.DeltaTime > 0.f ? 1.f / io.DeltaTime : 0.f);
  ImGui::Separator();
  ImGui::TextDisabled("INSERT menu  |  END quit  |  %.0f FPS", fps);

  ImGui::End();
}

}  // namespace render
