#pragma once

namespace ue {

/// Matriz 4x4 em ordem column-major, o layout que o OpenGL espera.
/// element(row, col) == m[col * 4 + row]
struct Mat4 {
    float m[16] = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1,
    };

    static Mat4 identity() { return {}; }

    static Mat4 ortho(float left, float right, float bottom, float top,
                      float nearPlane = -1.0f, float farPlane = 1.0f) {
        Mat4 out;
        out.m[0] = 2.0f / (right - left);
        out.m[5] = 2.0f / (top - bottom);
        out.m[10] = -2.0f / (farPlane - nearPlane);
        out.m[12] = -(right + left) / (right - left);
        out.m[13] = -(top + bottom) / (top - bottom);
        out.m[14] = -(farPlane + nearPlane) / (farPlane - nearPlane);
        out.m[15] = 1.0f;
        return out;
    }

    static Mat4 translation(float tx, float ty, float tz = 0.0f) {
        Mat4 out;
        out.m[12] = tx;
        out.m[13] = ty;
        out.m[14] = tz;
        return out;
    }

    static Mat4 scale(float sx, float sy, float sz = 1.0f) {
        Mat4 out;
        out.m[0] = sx;
        out.m[5] = sy;
        out.m[10] = sz;
        return out;
    }

    [[nodiscard]] Mat4 operator*(const Mat4& o) const {
        Mat4 out;
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    sum += m[k * 4 + row] * o.m[col * 4 + k];
                }
                out.m[col * 4 + row] = sum;
            }
        }
        return out;
    }
};

} // namespace ue
