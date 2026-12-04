// EngineTrigger.h
//
// One of the level's triggers (data\maps\<level>\triggers.xml, cinematriggers.xml): its events
// fire it, and its next update (every frame) runs its Lua script once. It keeps variables (Lua
// trigger:SetVar / Var; the scripts' SetVar / GetVar keep the story's on the trigger
// "GlobalVar"; TriggerVariableChangedEvent when one was set). Used through a pointer, see
// EngineObject.

#pragma once

#include "truxx/Server/Objects/Trigger.h"
#include "EngineProtocol.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// A trigger's variable: an engine value (AIParam) of one of these types.
struct TriggerVariable
{
    enum class Type : std::int32_t  // EngineProtocolVariableType
    {
        Undefined = EngineProtocolVariableType_Undefined,
        Vector = EngineProtocolVariableType_Vector,
        Quaternion = EngineProtocolVariableType_Quaternion,
        Id = EngineProtocolVariableType_Id,
        Float = EngineProtocolVariableType_Float,
        String = EngineProtocolVariableType_String,
        IdList = EngineProtocolVariableType_IdList,
        StringList = EngineProtocolVariableType_StringList,
        Range = EngineProtocolVariableType_Range,
    };

    std::string name;
    Type type = Type::Undefined;
    float values[4]{};  // Float: values[0]; Vector: 0..2; Quaternion: 0..3
    int id = 0;         // Id
    std::string text;   // String
};

class EngineTrigger : public EngineObject
{
public:
    enum class State : std::int32_t
    {
        Waiting = 0,      // for its events
        Fired = 1,        // runs its script on its next update, then waits again
        Deactivated = 2,
    };

    static constexpr const EngineClassName* ClassName = &EngineClasses::Trigger;

    // The game events' ids (triggers.xml's eventid names; [trigger] in the engine data).
    // GE_OBJECT_ENTERS_LOCATION: an object entered the location the event names
    static constexpr std::int32_t ObjectEntersLocationEvent = 4;
    static constexpr std::int32_t ObjectLeavesLocationEvent = 5;  // GE_OBJECT_LEAVES_LOCATION
    static constexpr std::int32_t ObjectInLocationEvent = 6;      // GE_OBJECT_IN_LOCATION: while the object is in it
    static constexpr std::int32_t TimePeriodEvent = 13;          // GE_TIME_PERIOD: every GetTimePeriod seconds
    static constexpr std::int32_t FramesPassedEvent = 14;        // GE_FRAMES_PASSED
    static constexpr std::int32_t SkipCinematicEvent = 56;       // GE_SKIP_CINEMATIC
    static constexpr std::int32_t EndCinematicEvent = 57;        // GE_END_CINEMATIC
    static constexpr std::int32_t CinematicLineEvent = 58;       // GE_START_CINEMATIC_MSG: a cinema panel's line shows
    static constexpr std::int32_t CinematicFlyEvent = 59;        // GE_START_CINEMATIC_FLY
    static constexpr std::int32_t InCinematicEvent = 60;         // GE_IN_CINEMATIC
    static constexpr std::int32_t CinematicFadeInEvent = 61;     // GE_CINEMATIC_ENTER_FADE_IN
    static constexpr std::int32_t TownConditionalClosingEvent = 71;  // GE_TOWN_CONDITIONAL_CLOSING: a town's leave asks

    // One of the events it waits for (its triggers.xml <event>): the event's id and the name of the object it is
    // taken from (ObjName; for a location's event the location).
    struct Event
    {
        std::int32_t id = 0;
        std::string_view objectName;
    };
    static constexpr std::size_t MaximumObjectNameLength = 127;  // an event's ObjName read at most this long

    // The trigger with this id; null when there is none or it is not a trigger.
    static EngineTrigger* Find(int objectId) { return FindAs<EngineTrigger>(objectId); }

    State GetState() const { return static_cast<State>(Game().state); }
    // Its GE_TIME_PERIOD's timeout, seconds: while it waits, that event fires it again every period. 0: none known.
    float GetTimePeriod() const
    {
        return Game().timePeriod;
    }
    void SetState(State state)
    {
        Game().state = static_cast<std::int32_t>(state);
    }

    // Its script compiled (cleared when the script fails).
    bool HasScript() const { return Game().hasScript != 0; }
    // A script that raised a Lua error is not run again, until this sets it back.
    void SetHasScript(bool hasScript)
    {
        Game().hasScript = hasScript ? 1 : 0;
    }

    // The name of the object of the last event that fired it: for a location's event the location
    // (the trigger's ObjName), not what entered it. Empty: none.
    std::string_view GetCallObjectName() const
    {
        const char* const name = Game().callObjectName;
        return name != nullptr ? std::string_view(name) : std::string_view();
    }

    // Its events, in its triggers.xml's order (the names stay the trigger's: valid while it exists).
    std::vector<Event> GetEvents() const
    {
        std::vector<Event> events;
        const auto begin = reinterpret_cast<std::uintptr_t>(Game().eventsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(Game().eventsEnd);
        for (std::uintptr_t record = begin; begin != 0 && record + hta::Trigger::EventSize <= end;
             record += hta::Trigger::EventSize)
        {
            events.push_back({EngineMemory::Read<std::int32_t>(record),
                              EngineMemory::ReadText(EngineMemory::Read<std::uintptr_t>(record + hta::Trigger::EventObjectName),
                                                     MaximumObjectNameLength)});
        }
        return events;
    }

    // Its variables, in their names' order (lists and ranges: their type only).
    std::vector<TriggerVariable> GetVariables() const
    {
        const EngineProtocolApi& api = EngineProtocol::GetApi();
        const std::int32_t count = api.GetTriggerVariables(GetId(), nullptr, 0);
        if (count <= 0)
        {
            return {};
        }
        std::vector<EngineProtocolTriggerVariable> read(static_cast<std::size_t>(count));
        const std::int32_t readCount = api.GetTriggerVariables(GetId(), read.data(), count);
        std::vector<TriggerVariable> variables;
        for (std::int32_t index = 0; index < readCount && index < count; ++index)
        {
            const EngineProtocolTriggerVariable& source = read[static_cast<std::size_t>(index)];
            TriggerVariable& variable = variables.emplace_back();
            variable.name = source.name != nullptr ? source.name : "";
            variable.type = static_cast<TriggerVariable::Type>(source.type);
            for (std::size_t value = 0; value < 4; ++value)
            {
                variable.values[value] = source.values[value];
            }
            variable.id = source.id;
            variable.text = source.text != nullptr ? source.text : "";
        }
        return variables;
    }

    // Runs its script on its next update, as if its events had fired (also a deactivated one,
    // and one that was never updated yet).
    void Fire()
    {
        SetState(State::Fired);
        Game().updated = 1;
    }

private:
    // The game's own view of the trigger.
    hta::Trigger& Game() const { return *hta::Trigger::At(GetAddress()); }
};
