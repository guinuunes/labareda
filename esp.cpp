#include "render/esp.hpp"

#include "sdk/bones.hpp"
#include "sdk/offsets.hpp"
#include "sdk/player.hpp"
#include "memory/process.hpp"
#include "util/log.hpp"

#include "imgui.h"

#include <algorithm>
#include <cstdio>

namespace render {
    namespace {

        template<typename T>
        T Clamp(T value, T min, T max) {
            if (value < min) return min;
            if (value > max) return max;
            return value;
        }

        // Matriz imediata - atualizada UMA VEZ por frame no início do DrawEsp
        static float s_imm_matrix[16]   = {0};
        static bool  s_imm_matrix_valid = false;

        void RefreshImmediateMatrix() {
            static uintptr_t s_unity_base     = 0;
            static int       s_check_counter  = 0;
            static bool      s_logged_status  = false;

            // Re-lê o base a cada 300 frames (~5s)
            if (s_check_counter++ >= 300 || !s_unity_base) {
                s_unity_base = memory::g_proc.ModuleBase(L"UnityPlayer.dll");
                s_check_counter = 0;
                s_logged_status = false;  // Força re-log
            }

            s_imm_matrix_valid = false;

            if (!s_unity_base || !memory::Process::IsLikelyUserPtr(s_unity_base)) {
                if (!s_logged_status) {
                    LOG_WRN("[IMM] UnityPlayer.dll base NOT FOUND - usando fallback");
                    s_logged_status = true;
                }
                return;
            }

            if (core::TryReadImmediateViewMatrix(s_unity_base, s_imm_matrix)) {
                s_imm_matrix_valid = true;
                if (!s_logged_status) {
                    LOG_INF("[IMM] matriz imediata OK via GOM (zero delay ativo)");
                    s_logged_status = true;
                }
                return;
            }
            if (core::TryReadImmediateViewMatrixAlt(s_unity_base, s_imm_matrix)) {
                s_imm_matrix_valid = true;
                if (!s_logged_status) {
                    LOG_INF("[IMM] matriz imediata OK via GOM-ALT");
                    s_logged_status = true;
                }
                return;
            }

            if (!s_logged_status) {
                LOG_WRN("[IMM] GOM offset NAO encontrou matriz - usando fallback cacheado (DRIFT ATIVO)");
                LOG_WRN("[IMM] UnityPlayer base=0x%llX - offset 0x17C1F18 pode estar desatualizado",
                        static_cast<unsigned long long>(s_unity_base));
                s_logged_status = true;
            }
        }

        bool Project(const sdk::Vec3& world, const core::CameraFrame& cam, sdk::Vec2& out) {
            // Usa matriz imediata com matemática row-major igual à outra base (zero delay)
            if (s_imm_matrix_valid) {
                if (sdk::WorldToScreenRowMajor(world, s_imm_matrix, cam.screen_w, cam.screen_h, out))
                    return true;
            }
            // Fallback: matriz cacheada do snapshot
            return sdk::WorldToScreenMatrix(world, cam.view_proj, cam.screen_w, cam.screen_h, out);
        }

        void DrawSkeleton(const sdk::PlayerInfo& p, const core::CameraFrame& cam, ImDrawList* dl) {
            const ImU32 skelCol = IM_COL32(220, 220, 255, 225);
            const ImU32 shadowCol = IM_COL32(0, 0, 0, 180);

            sdk::Vec2 projectedBones[sdk::kBoneCount];
            bool boneOnScreen[sdk::kBoneCount] = { false };

            for (int i = 0; i < sdk::kBoneCount; ++i) {
                if (!p.bones.valid[i]) continue;
                if (Project(p.bones.world[i], cam, projectedBones[i])) {
                    boneOnScreen[i] = true;
                }
            }

            float dist = p.distance;
            float thickness = Clamp(25.f / dist, 0.8f, 2.5f);

            // First pass: draw shadows (slightly thicker black outline)
            const float shadowThickness = thickness + 1.5f;
            for (const auto& edge : sdk::kSkeletonEdges) {
                const int idxA = static_cast<int>(edge.a);
                const int idxB = static_cast<int>(edge.b);
                if (idxA >= 0 && idxA < sdk::kBoneCount && idxB >= 0 && idxB < sdk::kBoneCount) {
                    if (boneOnScreen[idxA] && boneOnScreen[idxB]) {
                        dl->AddLine(
                            ImVec2(projectedBones[idxA].x, projectedBones[idxA].y),
                            ImVec2(projectedBones[idxB].x, projectedBones[idxB].y),
                            shadowCol, shadowThickness
                        );
                    }
                }
            }

            // Second pass: draw main lines (thinner colored)
            for (const auto& edge : sdk::kSkeletonEdges) {
                const int idxA = static_cast<int>(edge.a);
                const int idxB = static_cast<int>(edge.b);
                if (idxA >= 0 && idxA < sdk::kBoneCount && idxB >= 0 && idxB < sdk::kBoneCount) {
                    if (boneOnScreen[idxA] && boneOnScreen[idxB]) {
                        dl->AddLine(
                            ImVec2(projectedBones[idxA].x, projectedBones[idxA].y),
                            ImVec2(projectedBones[idxB].x, projectedBones[idxB].y),
                            skelCol, thickness
                        );
                    }
                }
            }
        }

        void DrawBox(const sdk::PlayerInfo& p, const core::CameraFrame& cam, ImDrawList* dl, ImU32 col) {
            sdk::Vec2 headS, feetS;
            if (!Project(p.head_position, cam, headS)) return;
            if (!Project(p.position, cam, feetS)) return;

            float height = std::abs(headS.y - feetS.y);
            if (height < 2.f) return;

            float width = height / 3.8f;
            float centerX = (headS.x + feetS.x) * 0.5f;

            float pad = std::max(2.f, height * 0.06f);
            float x = centerX - width - pad;
            float y = headS.y - pad;
            float w = width * 2.f + pad * 2.f;
            float h = height + pad * 2.f;

            float cornerSize = std::min(w * 0.25f, h * 0.25f);
            float borderSize = Clamp(height * 0.025f, 0.8f, 2.5f);

            dl->AddLine(ImVec2(x, y + cornerSize), ImVec2(x, y), col, borderSize);
            dl->AddLine(ImVec2(x, y), ImVec2(x + cornerSize, y), col, borderSize);

            dl->AddLine(ImVec2(x + w - cornerSize, y), ImVec2(x + w, y), col, borderSize);
            dl->AddLine(ImVec2(x + w, y), ImVec2(x + w, y + cornerSize), col, borderSize);

            dl->AddLine(ImVec2(x, y + h - cornerSize), ImVec2(x, y + h), col, borderSize);
            dl->AddLine(ImVec2(x, y + h), ImVec2(x + cornerSize, y + h), col, borderSize);

            dl->AddLine(ImVec2(x + w - cornerSize, y + h), ImVec2(x + w, y + h), col, borderSize);
            dl->AddLine(ImVec2(x + w, y + h - cornerSize), ImVec2(x + w, y + h), col, borderSize);
        }

        void DrawHealthBar(const sdk::PlayerInfo& p, const core::CameraFrame& cam, ImDrawList* dl) {
            sdk::Vec2 headS, feetS;
            if (!Project(p.head_position, cam, headS)) return;
            if (!Project(p.position, cam, feetS)) return;

            float height = std::abs(headS.y - feetS.y);
            if (height < 2.f) return;

            float width = height / 3.8f;
            float pad = std::max(2.f, height * 0.06f);
            float centerX = (headS.x + feetS.x) * 0.5f;

            float x = centerX - width - pad - 5.f;
            float y = headS.y - pad;
            float barH = height + pad * 2.f;
            float barW = 3.5f;

            float frac = Clamp(p.health / p.max_health, 0.f, 1.f);
            float fillH = barH * frac;

            ImU32 healthColor;
            if (frac < 0.3f) healthColor = IM_COL32(220, 40, 40, 255);
            else if (frac < 0.6f) healthColor = IM_COL32(220, 180, 40, 255);
            else healthColor = IM_COL32(40, 220, 80, 255);

            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + barW, y + barH), IM_COL32(30, 30, 30, 180));
            dl->AddRectFilled(ImVec2(x, y + barH - fillH), ImVec2(x + barW, y + barH), healthColor);
        }

        void DrawName(const sdk::PlayerInfo& p, const core::CameraFrame& cam, ImDrawList* dl, ImU32 col) {
            sdk::Vec2 headS, feetS;
            if (!Project(p.head_position, cam, headS)) return;
            if (!Project(p.position, cam, feetS)) return;

            char line[192];
            if (!p.name.empty() && p.distance > 0.f) {
                std::snprintf(line, sizeof(line), "%s [%.0fm]", p.name.c_str(), p.distance);
            }
            else if (!p.name.empty()) {
                std::snprintf(line, sizeof(line), "%s", p.name.c_str());
            }
            else if (p.distance > 0.f) {
                std::snprintf(line, sizeof(line), "%.0fm", p.distance);
            }
            else {
                return;
            }

            const ImVec2 ts = ImGui::CalcTextSize(line);
            float tx = (headS.x + feetS.x) * 0.5f - ts.x * 0.5f;
            float ty = headS.y - ts.y - 4.f;

            dl->AddText(ImVec2(tx + 1.f, ty + 1.f), IM_COL32(0, 0, 0, 200), line);
            dl->AddText(ImVec2(tx, ty), col, line);
        }

    }  // namespace

    void DrawEsp(const sdk::PlayerList& players, const core::CameraFrame& cam) {
        const auto& esp = sdk::g_cfg.esp;
        if (!esp.enabled || !cam.valid)
            return;

        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        if (!dl)
            return;

        // Lê matriz direto da memória AGORA (zero delay, igual à outra base)
        RefreshImmediateMatrix();

        const float minDist = esp.min_distance > 0.f ? esp.min_distance : 2.f;

        for (const auto& p : players) {
            if (p.is_local)
                continue;
            if (!p.position.IsSane())
                continue;
            if (p.distance > 0.f && p.distance < minDist)
                continue;
            if (p.distance > esp.max_distance)
                continue;
            if (!esp.show_sleepers && p.IsSleeping())
                continue;

            ImU32 col = IM_COL32(80, 255, 120, 255);
            if (p.IsWounded())
                col = IM_COL32(255, 200, 40, 255);
            if (p.IsSleeping())
                col = IM_COL32(160, 160, 160, 255);

            if (esp.skeleton) {
                DrawSkeleton(p, cam, dl);
            }

            if (esp.box) {
                DrawBox(p, cam, dl, col);
            }

            if (esp.name) {
                DrawName(p, cam, dl, IM_COL32(255, 255, 255, 255));
            }

            if (esp.health && p.max_health > 0.f) {
                DrawHealthBar(p, cam, dl);
            }
        }
    }

}  // namespace render