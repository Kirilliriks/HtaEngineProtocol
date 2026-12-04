// EngineLocation.h
//
// An area of the level (class "Location", the level's dynamicscene.xml): a sphere that raises
// GE_OBJECT_ENTERS_LOCATION and GE_OBJECT_LEAVES_LOCATION for what crosses it. A map's arrival point
// names the exit it belongs to (ExitLocation); an exit may carry the map it leads to
// (PassageAddress). Used through a pointer, see EngineObject.

#pragma once

#include "EngineProtocol.h"
#include "objects/EnginePhysicObject.h"
#include "truxx/Server/Objects/Location.h"

#include <string_view>

class EngineLocation : public EnginePhysicObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::Location;

    // The location with this id; null when there is none or it is not a location.
    static EngineLocation* Find(int objectId) { return FindAs<EngineLocation>(objectId); }

    // The radius of its sphere (the scene's Radius); 0 when it has no geometry.
    float GetRadius() const { return EngineProtocol::GetApi().GetLocationRadius(GetAddress()); }

    // Whether the object with that id entered it and has not left (every object, not only the player's truck): it
    // raises GE_OBJECT_ENTERS_LOCATION for it only as it comes in.
    bool ContainsObject(int objectId) const
    {
        const EngineProtocolApi& api = EngineProtocol::GetApi();
        return api.LocationContainsObject != nullptr && api.LocationContainsObject(GetAddress(), objectId) != 0;
    }

    // The name of the location that is this arrival point's exit (the scene's ExitLocation); empty: none.
    std::string_view GetExitLocationName() const
    {
        return ReadText(hta::Location::At(GetAddress())->exitLocation);
    }

    // "<map> <arrival location>" of the map this exit leads to (the scene's PassageAddress); empty: none.
    std::string_view GetPassageAddress() const
    {
        return ReadText(hta::Location::At(GetAddress())->passageAddress);
    }

private:
    // An engine string's text: its first field (null while empty).
    static std::string_view ReadText(const char* text)
    {
        return text != nullptr ? std::string_view(text) : std::string_view();
    }
};
