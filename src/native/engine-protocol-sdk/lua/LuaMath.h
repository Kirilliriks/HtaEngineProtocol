// LuaMath.h
//
// The engine's Lua vector types (CVector, Quaternion) <-> the SDK's Vector3 / Quaternion.

#pragma once

#include "lua/LuaValue.h"
#include "math/MathTypes.h"

class LuaMath
{
public:
    LuaMath() = delete;

    // Engine built-ins CVector(x, y, z) and Quaternion(x, y, z, w).
    static LuaValue CreateVector(const Vector3& vector);
    static LuaValue CreateQuaternion(const Quaternion& quaternion);

    // A CVector / Quaternion returned by the engine (fields x, y, z(, w); or their text form).
    static bool ReadVector(const LuaValue& engineVector, Vector3& vector);
    static bool ReadQuaternion(const LuaValue& engineQuaternion, Quaternion& quaternion);
};
