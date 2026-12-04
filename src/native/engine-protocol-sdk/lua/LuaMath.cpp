// LuaMath.cpp

#include "lua/LuaMath.h"

#include "lua/LuaScript.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    // Reads every number out of a text such as "(0.927, 0.008, 0.375)".
    std::vector<float> ParseNumbers(std::string_view text)
    {
        std::string separated(text);
        std::ranges::replace_if(
            separated, [](char character) { return character == '(' || character == ')' || character == ','; }, ' ');
        std::istringstream stream(separated);
        std::vector<float> numbers;
        for (float number; stream >> number;)
        {
            numbers.push_back(number);
        }
        return numbers;
    }

    bool ReadNumberField(const LuaValue& object, std::string_view fieldName, float& number)
    {
        const LuaValue field = LuaScript::GetField(object, fieldName);
        if (!field.IsNumber())
        {
            return false;
        }
        number = static_cast<float>(field.AsNumber());
        return true;
    }
}

LuaValue LuaMath::CreateVector(const Vector3& vector)
{
    return LuaScript::CallFunction("CVector", {vector.x, vector.y, vector.z});
}

LuaValue LuaMath::CreateQuaternion(const Quaternion& quaternion)
{
    return LuaScript::CallFunction("Quaternion", {quaternion.x, quaternion.y, quaternion.z, quaternion.w});
}

bool LuaMath::ReadVector(const LuaValue& engineVector, Vector3& vector)
{
    if (!engineVector.IsReference())
    {
        return false;
    }
    // Preferred: the x, y and z fields (full precision).
    Vector3 fromFields;
    if (ReadNumberField(engineVector, "x", fromFields.x) && ReadNumberField(engineVector, "y", fromFields.y) &&
        ReadNumberField(engineVector, "z", fromFields.z))
    {
        vector = fromFields;
        return true;
    }
    // Fallback: the text form "(x, y, z)" (three decimals).
    const std::vector<float> numbers = ParseNumbers(LuaScript::ToDisplayString(engineVector));
    if (numbers.size() < 3)
    {
        return false;
    }
    vector = {numbers[0], numbers[1], numbers[2]};
    return true;
}

bool LuaMath::ReadQuaternion(const LuaValue& engineQuaternion, Quaternion& quaternion)
{
    if (!engineQuaternion.IsReference())
    {
        return false;
    }
    Quaternion fromFields;
    if (ReadNumberField(engineQuaternion, "x", fromFields.x) && ReadNumberField(engineQuaternion, "y", fromFields.y) &&
        ReadNumberField(engineQuaternion, "z", fromFields.z) && ReadNumberField(engineQuaternion, "w", fromFields.w))
    {
        quaternion = fromFields;
        return true;
    }
    const std::vector<float> numbers = ParseNumbers(LuaScript::ToDisplayString(engineQuaternion));
    if (numbers.size() < 4)
    {
        return false;
    }
    quaternion = {numbers[0], numbers[1], numbers[2], numbers[3]};
    return true;
}
