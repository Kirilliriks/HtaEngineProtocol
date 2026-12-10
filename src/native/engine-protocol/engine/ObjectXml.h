// ObjectXml.h
//
// One object as the game's save writes it, and a new object made from that, as the save's load
// makes one: the object's own SaveToXml ([objects] object-save-to-xml-function: its prototype,
// name, affixes, its class's own values and every child it keeps - a truck's parts, guns and trunk)
// into an "Object" node of the game's XmlFile, and dynamic-scene-load-object for the way back (a
// new id; the object where the text puts it), finished as the game's Clone finishes the object it
// makes from XML (its setup and activation, and its children's). Everything stays in memory: the XmlFile reads and
// writes the text through a stream of EngineProtocol's (the three stream functions it calls,
// [repository] stream-*-function). The same file carries a window's game data (its part of the
// save's "GUI" node) both ways.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Engine
{
    class ObjectXml
    {
    public:
        ObjectXml() = delete;

        // The object's text (windows-1251 XML, the game's own declaration first); nothing when it
        // cannot be written (logged). Game thread.
        static std::optional<std::string> Save(std::uintptr_t object);
        // A new object from such text (its first "Object" element), named name (null: as the text
        // names it): its id, -1 when none was made (logged). Game thread.
        // asSaved: as a save's load makes it (the objects manager's save mode 1 and its saved objects' load count
        // around it): what the text holds and nothing more - a part keeps the gadgets' changes its own fields carry,
        // a slot the text leaves empty stays empty; the "ObjectId" a text written in a save's mode names is kept.
        static std::int32_t Load(std::string_view text, const char* name, bool asSaved = false);

        // A window's game data as the game's save writes it, under a "GUI" element: the window's own
        // GameDataSave (e.g. the journal's lists), as text; nothing when it cannot be written (logged).
        // And such text read back by its GameDataLoad, which replaces what the window holds; false when
        // it failed (logged). Game thread.
        static std::optional<std::string> SaveWindow(std::uintptr_t window);
        static bool LoadWindow(std::uintptr_t window, std::string_view text);
    };
}
