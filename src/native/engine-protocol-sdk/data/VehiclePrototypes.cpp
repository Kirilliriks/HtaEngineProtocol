// VehiclePrototypes.cpp

#include "data/VehiclePrototypes.h"
#include "tools/PathText.h"

#include <pugixml.hpp>

#include <algorithm>
#include <string_view>
#include <vector>

bool VehiclePrototypes::Load(const std::filesystem::path& gameDirectory, std::string& errorMessage)
{
    const std::filesystem::path objectsDirectory = gameDirectory / "data" / "gamedata" / "gameobjects";
    partSlotNames.clear();
    ReadFile(objectsDirectory / "vehicles.xml", errorMessage);
    if (!errorMessage.empty())
    {
        return false;
    }
    ReadFile(objectsDirectory / "vehicleparts.xml", errorMessage);

    // body slots first, in this order
    std::vector<std::string> ordered;
    for (const std::string_view bodySlot : BodySlotNames)
    {
        if (const auto slot = std::ranges::find(partSlotNames, bodySlot); slot != partSlotNames.end())
        {
            ordered.push_back(*slot);
            partSlotNames.erase(slot);
        }
    }
    std::ranges::sort(partSlotNames);
    ordered.insert(ordered.end(), partSlotNames.begin(), partSlotNames.end());
    partSlotNames = std::move(ordered);
    return errorMessage.empty();
}

void VehiclePrototypes::ReadFile(const std::filesystem::path& filePath, std::string& errorMessage)
{
    pugi::xml_document document;
    // parse_fragment: the game's files are not always a single-root XML document
    const pugi::xml_parse_result result =
        document.load_file(filePath.c_str(), pugi::parse_default | pugi::parse_fragment);
    if (!result)
    {
        errorMessage = PathText(filePath) + ": " + result.description() + " at byte " + std::to_string(result.offset);
        return;
    }

    // every <Part> and named <Slot> element, however deep it is nested (a gadget's <Slot> has no name)
    std::vector<pugi::xml_node> pending{document};
    while (!pending.empty())
    {
        const pugi::xml_node node = pending.back();
        pending.pop_back();
        for (const pugi::xml_node child : node.children())
        {
            pending.push_back(child);
        }
        const std::string_view element = node.name();
        if (element != "Part" && element != "Slot")
        {
            continue;
        }
        const std::string slotName = node.attribute(element == "Part" ? "id" : "Name").as_string();
        if (!slotName.empty() && std::ranges::find(partSlotNames, slotName) == partSlotNames.end())
        {
            partSlotNames.push_back(slotName);
        }
    }
}
