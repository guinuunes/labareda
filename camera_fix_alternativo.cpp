// Arquivo alternativo: camera_fix_alternativo.cpp
// Use este se o problema de matriz VP persistir

#include "core/camera.hpp"

#include "memory/process.hpp"
#include "sdk/il2cpp.hpp"
#include "sdk/offsets.hpp"
#include "sdk/transform.hpp"
#include "sdk/typeinfo_resolve.hpp"
#include "util/log.hpp"

#include <cmath>

namespace core {
    namespace {

        float g_last_logged_fov = -1.f;
        uintptr_t g_last_cam_tf = 0;
        uint64_t g_frame_counter = 0;

        float ReadGameFov(uintptr_t gameAssembly) {
            if (!gameAssembly) return 0.f;
            const auto& o = sdk::g_cfg.offsets;
            const auto& ti = sdk::ResolveTypeInfos(gameAssembly);
            uintptr_t tiGfx = memory::Process::IsLikelyUserPtr(ti.graphics)
                ? ti.graphics
                : sdk::ReadTypeInfo(gameAssembly, o.Graphics_TypeInfo);
            if (memory::Process::IsLikelyUserPtr(tiGfx) && sdk::TypeInfoNameIs(tiGfx, "Graphics")) {
                uintptr_t st = sdk::ReadStaticFields(tiGfx);
                if (memory::Process::IsLikelyUserPtr(st)) {
                    float fov = memory::g_proc.Read<float>(st + o.graphics_fov);
                    if (fov > 1.f && fov < 120.f) return fov;
                }
            }
            return 70.f;
        }

    }  // namespace

    bool UpdateCamera(uintptr_t gameAssembly, float screenW, float screenH, CameraFrame& out) {
        out = {};
        out.screen_w = screenW;
        out.screen_h = screenH;
        out.frame_id = ++g_frame_counter;

        const float gameFov = ReadGameFov(gameAssembly);
        out.fov = (gameFov > 1.f && gameFov < 120.f) ? gameFov : 70.f;
        out.fov_from_game = out.fov != 70.f;

        if (std::fabs(out.fov - g_last_logged_fov) > 0.05f) {
            LOG_INF("camera FOV=%.2f", out.fov);
            g_last_logged_fov = out.fov;
        }

        const auto& o = sdk::g_cfg.offsets;
        const auto& ti = sdk::ResolveTypeInfos(gameAssembly);
        const uintptr_t typeInfo = ti.main_camera
            ? ti.main_camera
            : sdk::ReadTypeInfo(gameAssembly, o.MainCamera_TypeInfo);
        if (!memory::Process::IsLikelyUserPtr(typeInfo)) return false;

        const uintptr_t statics = sdk::ReadStaticFields(typeInfo);
        if (!memory::Process::IsLikelyUserPtr(statics)) return false;

        const uintptr_t camTf = memory::g_proc.Read<uintptr_t>(statics + o.mainCameraTransform);
        if (!memory::Process::IsLikelyUserPtr(camTf)) return false;

        if (camTf != g_last_cam_tf) {
            LOG_DBG("cam tf -> 0x%llX", static_cast<unsigned long long>(camTf));
            g_last_cam_tf = camTf;
        }

        const sdk::TransformWorld tw = sdk::ReadTransformWorld(camTf);
        if (!tw.ok) return false;

        out.position = tw.position;

        sdk::Vec3 fwd = tw.rotation.Forward().Normalized();
        sdk::Vec3 upv = tw.rotation.Up().Normalized();
        sdk::Vec3 rgt = upv.Cross(fwd).Normalized();
        if (rgt.IsZero()) rgt = tw.rotation.Right().Normalized();
        upv = fwd.Cross(rgt).Normalized();

        if (fwd.IsZero() || rgt.IsZero() || upv.IsZero()) return false;

        out.forward = fwd;
        out.right   = rgt;
        out.up      = upv;

        // SEMPRE usa matriz calculada (mais estável que tentar ler da memória)
        const float aspect = screenW / (screenH > 1.f ? screenH : 1.f);
        const sdk::Mat4 vp = sdk::BuildViewProjection(
            out.position, out.right, out.up, out.forward, out.fov, aspect, 0.01f, 5000.f);
        for (int i = 0; i < 16; ++i) out.view_proj[i] = vp.m[i];

        out.valid = out.position.IsSane();
        
        // Log de debug
        static uint64_t last_debug_log = 0;
        if (out.frame_id - last_debug_log > 100) {
            LOG_DBG("camera (CALCULATED) frame %llu: pos(%.1f,%.1f,%.1f) fov=%.1f screen=%dx%d", 
                   out.frame_id, out.position.x, out.position.y, out.position.z, 
                   out.fov, (int)screenW, (int)screenH);
            last_debug_log = out.frame_id;
        }
        
        return out.valid;
    }

    CameraFrame LerpCamera(const CameraFrame& a, const CameraFrame& b, float t) {
        CameraFrame result = b;
        t = (t < 0.f) ? 0.f : ((t > 1.f) ? 1.f : t);
        
        if (!a.valid || t >= 1.f) {
            result.lerp_factor = t;
            return result;
        }
        
        // Interpola apenas posição (mantém rotação e matriz do frame atual)
        result.position = a.position * (1.f - t) + b.position * t;
        result.lerp_factor = t;
        return result;
    }

    bool IsViewProjValid(const float vp[16]) {
        if (!vp) return false;
        
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(vp[i])) return false;
        }
        
        return true;
    }

}  // namespace core