// LuaValue.h
//
// A value copied out of (or about to be pushed into) the game's Lua interpreter.
// Plain values (nil, boolean, number, string) are stored directly. Tables, userdata and
// functions - for example a vehicle object returned by GetPlayerVehicle() - are kept alive
// in Lua through a reference that LuaScript owns; the reference is released automatically
// when the last LuaValue copy holding it is destroyed.
//
// Game thread only, as Lua itself: the last copy of a reference releases it in the game's Lua
// state and in LuaScript's unsynchronized slot list, on whatever thread drops it. So a LuaValue
// holding a reference is never handed to, kept by or destroyed on another thread (a debug build
// asserts it); give another thread plain values instead.

#pragma once

#include "lua/GameLua.h"

#include <concepts>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

class LuaScript;

class LuaValue
{
public:
    LuaValue() = default;

    // Exactly bool (so that a string literal never turns into a boolean).
    template <std::same_as<bool> Boolean>
    LuaValue(Boolean boolean) : value(static_cast<bool>(boolean))
    {
    }
    LuaValue(int number) : value(static_cast<double>(number)) {}
    LuaValue(float number) : value(static_cast<double>(number)) {}
    LuaValue(double number) : value(number) {}
    // Any text: string literals, std::string, std::string_view.
    template <std::convertible_to<std::string_view> Text>
    LuaValue(const Text& text) : value(std::string(std::string_view(text)))
    {
    }

    bool IsNil() const { return std::holds_alternative<std::monostate>(value); }
    bool IsBoolean() const { return std::holds_alternative<bool>(value); }
    bool IsNumber() const { return std::holds_alternative<double>(value); }
    bool IsString() const { return std::holds_alternative<std::string>(value); }
    bool IsReference() const { return std::holds_alternative<std::shared_ptr<ReferenceSlot>>(value); }

    // Lua truthiness: everything except nil and false is true.
    bool IsTrue() const { return !IsNil() && !(IsBoolean() && !std::get<bool>(value)); }

    bool AsBoolean(bool defaultValue = false) const;
    double AsNumber(double defaultValue = 0.0) const;
    std::string_view AsString() const;  // empty for anything that is not a string

    // For references: the Lua type of the referenced value (Table, UserData, ...).
    GameLua::ValueType GetReferencedType() const;

private:
    friend class LuaScript;

    struct ReferenceSlot;

    std::variant<std::monostate, bool, double, std::string, std::shared_ptr<ReferenceSlot>> value;
};
