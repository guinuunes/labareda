#include "core/camera.hpp"

#include "memory/process.hpp"
#include "sdk/il2cpp.hpp"
#include "sdk/offsets.hpp"
#include "sdk/transform.hpp"
#include "sdk/typeinfo_resolve.hpp"
#include "util/log.hpp"

#include <cmath>

// Matriz view-projection global atualizada no ESP loop (zero delay)
float core::g_immediate_view_proj[16] = {0};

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

        // Tenta ler matriz VP via caminho do objeto nativo da câmera
        bool TryGetViewProjFromCamera(uintptr_t cameraObj, const sdk::Offsets& o, float vp[16]) {
            if (!memory::Process::IsLikelyUserPtr(cameraObj)) return false;

            const uintptr_t nativeCam = memory::g_proc.Read<uintptr_t>(cameraObj + o.m_CachedPtr);
            if (!memory::Process::IsLikelyUserPtr(nativeCam)) return false;

            sdk::Mat4 vpMatrix{};

            // Tenta offset configurado primeiro
            if (memory::g_proc.ReadRaw(nativeCam + o.native_camera_matrix, &vpMatrix, sizeof(vpMatrix))) {
                float sum = 0.f;
                for (int i = 0; i < 16; ++i) sum += std::fabs(vpMatrix.m[i]);
                if (sum > 0.1f && std::isfinite(vpMatrix.m[15]) && std::fabs(vpMatrix.m[15]) > 0.0001f) {
                    for (int i = 0; i < 16; ++i) vp[i] = vpMatrix.m[i];
                    return true;
                }
            }

            // Tenta outros offsets comuns
            const uintptr_t common_offsets[] = { 0x2E4, 0x2F4, 0x304, 0x314, 0x324, 0x334 };
            for (uintptr_t offset : common_offsets) {
                if (memory::g_proc.ReadRaw(nativeCam + offset, &vpMatrix, sizeof(vpMatrix))) {
                    float sum = 0.f;
                    for (int i = 0; i < 16; ++i) sum += std::fabs(vpMatrix.m[i]);
                    if (sum > 0.1f && std::isfinite(vpMatrix.m[15]) && std::fabs(vpMatrix.m[15]) > 0.0001f) {
                        LOG_DBG("found VP matrix at offset 0x%llX", static_cast<unsigned long long>(offset));
                        for (int i = 0; i < 16; ++i) vp[i] = vpMatrix.m[i];
                        return true;
                    }
                }
            }

            return false;
        }

    }  // namespace

    // Lê matriz view-projection diretamente via Game Object Manager
    // Caminho igual à outra base: UnityPlayer.dll + 0x17C1F18 -> 0x8 -> 0x10 -> 0x30 -> 0x18 -> 0x2E4
    // Zero delay - lida no mesmo frame que o ESP desenha
    // Matriz guardada em row-major para uso com WorldToScreenRowMajor
    bool TryReadImmediateViewMatrix(uintptr_t unityPlayerBase, float out_matrix[16]) {
        if (!unityPlayerBase || !memory::Process::IsLikelyUserPtr(unityPlayerBase))
            return false;

        uintptr_t gomPtr = memory::g_proc.Read<uintptr_t>(unityPlayerBase + 0x17C1F18);
        if (!memory::Process::IsLikelyUserPtr(gomPtr)) return false;

        uintptr_t taggedObjects = memory::g_proc.Read<uintptr_t>(gomPtr + 0x8);
        if (!memory::Process::IsLikelyUserPtr(taggedObjects)) return false;

        uintptr_t gameObject = memory::g_proc.Read<uintptr_t>(taggedObjects + 0x10);
        if (!memory::Process::IsLikelyUserPtr(gameObject)) return false;

        uintptr_t objectClass = memory::g_proc.Read<uintptr_t>(gameObject + 0x30);
        if (!memory::Process::IsLikelyUserPtr(objectClass)) return false;

        uintptr_t entity = memory::g_proc.Read<uintptr_t>(objectClass + 0x18);
        if (!memory::Process::IsLikelyUserPtr(entity)) return false;

        // Lê 16 floats direto (row-major como está na memória, igual à outra base)
        if (!memory::g_proc.ReadRaw(entity + 0x2E4, out_matrix, sizeof(float) * 16))
            return false;

        // Valida
        float sum = 0.f;
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(out_matrix[i])) return false;
            sum += std::fabs(out_matrix[i]);
        }
        // out_matrix[15] = _44 (último elemento, deve ser não-zero numa VP válida)
        if (sum < 0.1f || std::fabs(out_matrix[15]) < 0.0001f) return false;

        // Atualiza global
        for (int i = 0; i < 16; ++i) g_immediate_view_proj[i] = out_matrix[i];

        return true;
    }

    // Fallback: tenta offsets alternativos do GOM
    bool TryReadImmediateViewMatrixAlt(uintptr_t unityPlayerBase, float out_matrix[16]) {
        if (!unityPlayerBase || !memory::Process::IsLikelyUserPtr(unityPlayerBase))
            return false;

        const uintptr_t gom_offsets[]    = { 0x17C1F18, 0x17C1F28, 0x17C1F38 };
        const uintptr_t matrix_offsets[] = { 0x2E4, 0x2F4, 0x304, 0x314, 0x324, 0x334 };

        for (uintptr_t gom_off : gom_offsets) {
            uintptr_t gomPtr = memory::g_proc.Read<uintptr_t>(unityPlayerBase + gom_off);
            if (!memory::Process::IsLikelyUserPtr(gomPtr)) continue;

            for (uintptr_t mat_off : matrix_offsets) {
                sdk::Mat4 matrix{};
                if (!memory::g_proc.ReadRaw(gomPtr + mat_off, &matrix, sizeof(matrix))) continue;

                float sum = 0.f;
                bool finite_ok = true;
                for (int i = 0; i < 16; ++i) {
                    if (!std::isfinite(matrix.m[i])) { finite_ok = false; break; }
                    sum += std::fabs(matrix.m[i]);
                }
                if (!finite_ok || sum < 0.1f || std::fabs(matrix.m[15]) < 0.0001f) continue;

                for (int i = 0; i < 16; ++i) out_matrix[i] = matrix.m[i];
                for (int i = 0; i < 16; ++i) g_immediate_view_proj[i] = out_matrix[i];
                LOG_DBG("immediate VP found: gom+0x%llX mat+0x%llX", gom_off, mat_off);
                return true;
            }
        }

        return false;
    }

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

        // Tenta obter matriz VP via native camera object
        bool nativeOk = false;
        const uintptr_t mainCameraObj = memory::g_proc.Read<uintptr_t>(statics + o.mainCamera);
        if (memory::Process::IsLikelyUserPtr(mainCameraObj)) {
            nativeOk = TryGetViewProjFromCamera(mainCameraObj, o, out.view_proj);
        }

        if (!nativeOk) {
            const float aspect = screenW / (screenH > 1.f ? screenH : 1.f);
            const sdk::Mat4 vp = sdk::BuildViewProjection(
                out.position, out.right, out.up, out.forward, out.fov, aspect, 0.01f, 5000.f);
            for (int i = 0; i < 16; ++i) out.view_proj[i] = vp.m[i];
        }

        bool vp_valid = IsViewProjValid(out.view_proj);
        if (!vp_valid) {
            const float aspect = screenW / (screenH > 1.f ? screenH : 1.f);
            const sdk::Mat4 vp = sdk::BuildViewProjection(
                out.position, out.right, out.up, out.forward, out.fov, aspect, 0.01f, 5000.f);
            for (int i = 0; i < 16; ++i) out.view_proj[i] = vp.m[i];
            vp_valid = true;
        }

        out.valid = out.position.IsSane() && vp_valid;

        static uint64_t last_debug_log = 0;
        if (out.frame_id - last_debug_log > 50) {
            LOG_DBG("camera frame %llu: pos(%.1f,%.1f,%.1f) fov=%.1f nativeVP=%d screen=%dx%d",
                   out.frame_id, out.position.x, out.position.y, out.position.z,
                   out.fov, nativeOk, (int)screenW, (int)screenH);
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

        result.position = a.position * (1.f - t) + b.position * t;
        result.forward  = (a.forward * (1.f - t) + b.forward * t).Normalized();
        result.right    = (a.right   * (1.f - t) + b.right   * t).Normalized();
        result.up       = (a.up      * (1.f - t) + b.up      * t).Normalized();
        result.fov      = a.fov * (1.f - t) + b.fov * t;
        for (int i = 0; i < 16; ++i)
            result.view_proj[i] = a.view_proj[i] * (1.f - t) + b.view_proj[i] * t;

        result.lerp_factor = t;
        return result;
    }

    bool IsViewProjValid(const float vp[16]) {
        if (!vp) return false;
        float sum_abs = 0.f;
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(vp[i])) return false;
            sum_abs += std::fabs(vp[i]);
        }
        if (sum_abs < 0.1f) return false;
        if (std::fabs(vp[15]) < 0.0001f) return false;
        return true;
    }

}  // namespace core
