// MathTypes.h
//
// The SDK's own vector and quaternion types. They are only plain data: values cross into the
// game through Lua (CVector(x, y, z) and Quaternion(x, y, z, w)), so their memory layout
// does not need to match the engine's own classes.

#pragma once

#include <cmath>

struct Vector3
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vector3() = default;
    Vector3(float x, float y, float z) : x(x), y(y), z(z) {}

    Vector3 operator+(const Vector3& other) const { return {x + other.x, y + other.y, z + other.z}; }
    Vector3 operator-(const Vector3& other) const { return {x - other.x, y - other.y, z - other.z}; }
    Vector3 operator*(float factor) const { return {x * factor, y * factor, z * factor}; }

    float Length() const { return std::sqrt(x * x + y * y + z * z); }
    float Dot(const Vector3& other) const { return x * other.x + y * other.y + z * other.z; }
};

struct Quaternion
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;

    Quaternion() = default;
    Quaternion(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}

    Quaternion Conjugate() const { return {-x, -y, -z, w}; }

    // Hamilton product: the rotation "other, then this".
    Quaternion operator*(const Quaternion& other) const
    {
        return {w * other.x + x * other.w + y * other.z - z * other.y,
                w * other.y - x * other.z + y * other.w + z * other.x,
                w * other.z + x * other.y - y * other.x + z * other.w,
                w * other.w - x * other.x - y * other.y - z * other.z};
    }

    // The rotation as axis * angle (radians), taking the shorter way round.
    Vector3 ToRotationVector() const
    {
        Quaternion shortest = w < 0.0f ? Quaternion(-x, -y, -z, -w) : *this;
        const float clampedW = shortest.w > 1.0f ? 1.0f : shortest.w;
        const float angle = 2.0f * std::acos(clampedW);
        const float sine = std::sqrt(1.0f - clampedW * clampedW);
        if (sine < 1e-4f)
        {
            return {};
        }
        return {shortest.x / sine * angle, shortest.y / sine * angle, shortest.z / sine * angle};
    }
};
