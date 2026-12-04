// VehiclePrototypes.h
//
// Every part slot name used in the game's vehicle prototypes, data\gamedata\gameobjects\
// vehicles.xml and vehicleparts.xml, read with pugixml: the slots their parts fill (<Part id =
// "CABIN_SMALL_GUN" ...>) and the ones a part offers in its inventory window's cells
// (<RepositoryDescription><Slot Name = "BASKET_SPECIAL_WEAPON" ...>, the mine and oil pushers' slot, which no
// prototype fills), to read and set a vehicle's parts by slot.
// Values of a vehicle's prototype come from memory instead (e.g. EngineVehicle::GetCameraHeight).

#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

class VehiclePrototypes
{
public:
    VehiclePrototypes() = delete;

    // Reads the files; false (and the reason in errorMessage) if vehicles.xml cannot be read.
    static bool Load(const std::filesystem::path& gameDirectory, std::string& errorMessage);

    // The body slots, in this order: setting a body part replaces what is mounted on it. The
    // chassis is the truck itself (its wheels, its own health).
    static constexpr std::string_view ChassisSlot = "CHASSIS";
    static constexpr std::string_view CabinSlot = "CABIN";
    static constexpr std::string_view BasketSlot = "BASKET";
    static constexpr std::array<std::string_view, 3> BodySlotNames = {ChassisSlot, CabinSlot, BasketSlot};

    // Every part slot name: the body slots (BodySlotNames) first, then the others (guns, ...).
    static const std::vector<std::string>& GetPartSlotNames() { return partSlotNames; }

private:
    static void ReadFile(const std::filesystem::path& filePath, std::string& errorMessage);

    static inline std::vector<std::string> partSlotNames;
};
