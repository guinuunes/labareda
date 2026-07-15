#pragma once

#include <cmath>
#include <cstdint>

namespace sdk {

    struct Vec2 {
        float x = 0.f;
        float y = 0.f;
    };

    struct Vec3 {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;

        Vec3 operator+(const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
        Vec3 operator-(const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
        Vec3 operator*(float s) const { return { x * s, y * s, z * s }; }
        Vec3 operator*(const Vec3& o) const { return { x * o.x, y * o.y, z * o.z }; }

        float Dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
        Vec3 Cross(const Vec3& o) const {
            return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x };
        }
        float Length() const { return std::sqrt(x * x + y * y + z * z); }
        float Distance(const Vec3& o) const { return (*this - o).Length(); }

        Vec3 Normalized() const {
            const float len = Length();
            if (len < 1e-6f)
                return {};
            return (*this) * (1.f / len);
        }

        bool IsZero() const { return x == 0.f && y == 0.f && z == 0.f; }

        bool IsSane() const {
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
                return false;
            const float lim = 100000.f;
            return std::fabs(x) < lim && std::fabs(y) < lim && std::fabs(z) < lim;
        }
    };

    struct Quat {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float w = 1.f;

        static Quat Identity() { return {}; }

        Quat operator*(const Quat& o) const {
            return {
                w * o.x + x * o.w + y * o.z - z * o.y,
                w * o.y - x * o.z + y * o.w + z * o.x,
                w * o.z + x * o.y - y * o.x + z * o.w,
                w * o.w - x * o.x - y * o.y - z * o.z,
            };
        }

        Vec3 Rotate(const Vec3& v) const {
            const float tx = 2.f * (y * v.z - z * v.y);
            const float ty = 2.f * (z * v.x - x * v.z);
            const float tz = 2.f * (x * v.y - y * v.x);
            return {
                v.x + w * tx + (y * tz - z * ty),
                v.y + w * ty + (z * tx - x * tz),
                v.z + w * tz + (x * ty - y * tx),
            };
        }

        Vec3 Forward() const { return Rotate({ 0.f, 0.f, 1.f }); }
        Vec3 Right() const { return Rotate({ 1.f, 0.f, 0.f }); }
        Vec3 Up() const { return Rotate({ 0.f, 1.f, 0.f }); }
    };

    struct Mat4 {
        float m[16]{};

        static Mat4 Identity() {
            Mat4 r{};
            r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.f;
            return r;
        }

        static Mat4 Multiply(const Mat4& a, const Mat4& b) {
            Mat4 r{};
            for (int c = 0; c < 4; ++c) {
                for (int row = 0; row < 4; ++row) {
                    r.m[c * 4 + row] = a.m[0 * 4 + row] * b.m[c * 4 + 0] + a.m[1 * 4 + row] * b.m[c * 4 + 1] +
                        a.m[2 * 4 + row] * b.m[c * 4 + 2] + a.m[3 * 4 + row] * b.m[c * 4 + 3];
                }
            }
            return r;
        }
    };

    inline bool WorldToScreen(const Vec3& world, const Vec3& camPos, const Vec3& camFwd,
        const Vec3& camRight, const Vec3& camUp, float fovDeg, float screenW,
        float screenH, Vec2& out) {
        if (screenW < 1.f || screenH < 1.f || fovDeg < 1.f || fovDeg > 179.f)
            return false;

        const Vec3 d = world - camPos;

        const float cx = d.Dot(camRight);
        const float cy = d.Dot(camUp);
        const float cz = d.Dot(camFwd);
        if (cz <= 0.005f)
            return false;

        const float aspect = screenW / screenH;
        const float fovRad = fovDeg * 0.017453292519943295f;
        const float top = std::tan(fovRad * 0.5f);
        if (top < 1e-8f)
            return false;

        const float px = cx / (cz * top * aspect);
        const float py = cy / (cz * top);

        out.x = (px + 1.f) * 0.5f * screenW;
        out.y = (1.f - py) * 0.5f * screenH;

        return std::isfinite(out.x) && std::isfinite(out.y);
    }

    inline bool WorldToScreenMatrix(const Vec3& world, const float vp[16], float screenW, float screenH,
        Vec2& out) {
        if (!vp || screenW < 1.f || screenH < 1.f)
            return false;

        const float x = world.x, y = world.y, z = world.z;
        const float clipX = vp[0] * x + vp[4] * y + vp[8] * z + vp[12];
        const float clipY = vp[1] * x + vp[5] * y + vp[9] * z + vp[13];
        const float clipW = vp[3] * x + vp[7] * y + vp[11] * z + vp[15];

        if (clipW < 0.0001f)
            return false;

        const float invW = 1.f / clipW;
        const float ndcX = clipX * invW;
        const float ndcY = clipY * invW;

        out.x = (ndcX + 1.f) * 0.5f * screenW;
        out.y = (1.f - ndcY) * 0.5f * screenH;
        return std::isfinite(out.x) && std::isfinite(out.y);
    }

    // Matemática exata da outra base (row-major, Vec * Matrix)
    // matrix layout: [_11,_12,_13,_14, _21,_22,_23,_24, _31,_32,_33,_34, _41,_42,_43,_44]
    // rightVec = col1(_11,_21,_31), upVec = col2(_12,_22,_32), transVec = col4(_14,_24,_34)
    inline bool WorldToScreenRowMajor(const Vec3& world, const float m[16], float screenW, float screenH,
        Vec2& out) {
        if (!m || screenW < 1.f || screenH < 1.f)
            return false;

        // Extrai colunas igual à outra base
        // m[0..3]   = linha 1: _11 _12 _13 _14
        // m[4..7]   = linha 2: _21 _22 _23 _24
        // m[8..11]  = linha 3: _31 _32 _33 _34
        // m[12..15] = linha 4: _41 _42 _43 _44
        const float rx = m[0], ry = m[4], rz = m[8];   // col1 = right
        const float ux = m[1], uy = m[5], uz = m[9];   // col2 = up
        const float tx = m[3], ty = m[7], tz = m[11];  // col4 = trans/forward

        const float px = world.x, py = world.y, pz = world.z;

        const float w = tx * px + ty * py + tz * pz + m[15]; // dot(transVec,pos) + _44
        if (w < 0.098f)
            return false;

        const float x = rx * px + ry * py + rz * pz + m[12]; // dot(rightVec,pos) + _41
        const float y = ux * px + uy * py + uz * pz + m[13]; // dot(upVec,pos)    + _42

        out.x = (screenW / 2.f) * (1.f + x / w);
        out.y = (screenH / 2.f) * (1.f - y / w);
        return std::isfinite(out.x) && std::isfinite(out.y);
    }

    inline Mat4 BuildViewProjection(const Vec3& pos, const Vec3& right, const Vec3& up,
        const Vec3& forward, float fovDeg, float aspect, float zNear = 0.01f,
        float zFar = 5000.f) {
        Mat4 view{};
        view.m[0] = right.x;
        view.m[1] = up.x;
        view.m[2] = forward.x;
        view.m[3] = 0.f;
        view.m[4] = right.y;
        view.m[5] = up.y;
        view.m[6] = forward.y;
        view.m[7] = 0.f;
        view.m[8] = right.z;
        view.m[9] = up.z;
        view.m[10] = forward.z;
        view.m[11] = 0.f;
        view.m[12] = -right.Dot(pos);
        view.m[13] = -up.Dot(pos);
        view.m[14] = -forward.Dot(pos);
        view.m[15] = 1.f;

        const float fovRad = fovDeg * 0.017453292519943295f;
        const float f = 1.f / std::tan(fovRad * 0.5f);
        Mat4 proj{};
        proj.m[0] = f / aspect;
        proj.m[5] = f;
        proj.m[10] = zFar / (zFar - zNear);
        proj.m[11] = 1.f;
        proj.m[14] = (-zFar * zNear) / (zFar - zNear);
        proj.m[15] = 0.f;

        return Mat4::Multiply(proj, view);
    }

}  // namespace sdk