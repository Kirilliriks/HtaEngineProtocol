// EngineTradeWindow.h
//
// The workshop exchange window run by its own code on a stand-in window that is never shown
// (EngineProtocol's TradeWindow). Open lists the two trucks as the window's opening lists them;
// GetPrice sums them again as the window's refresh does; Deal runs the game's exchange with it.
// The window is given up when this object goes. Game thread.
//
//     EngineTradeWindow window = EngineTradeWindow::Open(*town, *truck, *traded, *tryOn);
//     ... the trucks change as the window's drags change them ...
//     if (const std::optional<std::int32_t> cost = window.GetPrice(*truck); cost && window.Deal(*town, *truck)) ...

#pragma once

#include "EngineProtocol.h"
#include "objects/EngineObject.h"
#include "objects/EngineTown.h"
#include "objects/EngineVehicle.h"

#include <cstdint>
#include <optional>
#include <utility>

class EngineTradeWindow
{
public:
    EngineTradeWindow() = default;
    ~EngineTradeWindow() { Close(); }
    EngineTradeWindow(EngineTradeWindow&& other) noexcept : id(std::exchange(other.id, 0)) {}
    EngineTradeWindow& operator=(EngineTradeWindow&& other) noexcept
    {
        if (this != &other)
        {
            Close();
            id = std::exchange(other.id, 0);
        }
        return *this;
    }
    EngineTradeWindow(const EngineTradeWindow&) = delete;
    EngineTradeWindow& operator=(const EngineTradeWindow&) = delete;

    // A window for vehicle as the player's truck in town's workshop, traded (the truck for sale,
    // or the cabin or basket on a try-on truck of EngineVehicle::MakeTradeVehicle) and
    // tradeVehicle (the truck for sale or that try-on truck). Not open (IsOpen) when it could not
    // be made (logged).
    static EngineTradeWindow Open(EngineTown& town, EngineVehicle& vehicle, const EngineObject& traded,
                                       const EngineVehicle& tradeVehicle)
    {
        EngineTradeWindow price;
        price.id = EngineProtocol::GetApi().OpenTradeWindow(&town, &vehicle, traded.GetId(), tradeVehicle.GetId());
        return price;
    }

    bool IsOpen() const { return id > 0; }

    // What the trade costs now with vehicle as the player's truck: the workshop's side at its
    // town's buy prices minus the player's at its sell prices (below 0: the player gets money).
    // Nothing when not open, a truck is gone or an item has no price.
    std::optional<std::int32_t> GetPrice(EngineVehicle& vehicle) const
    {
        std::int32_t price = 0;
        if (!IsOpen() || EngineProtocol::GetApi().GetTradeWindowPrice(id, &vehicle, &price) == 0)
        {
            return std::nullopt;
        }
        return price;
    }

    // The window's deal on vehicle as the window's "deal" runs it (a cabin or basket: the try-on
    // truck's part goes onto vehicle, the try-on truck is deleted; a truck: vehicle's holder takes
    // the truck for sale in its place); the trunk items sold are those the window listed at its
    // opening. No money changes. False (logged): not open, or the game's deal did not do it.
    bool Deal(EngineTown& town, EngineVehicle& vehicle) const
    {
        return IsOpen() && EngineProtocol::GetApi().DealInTradeWindow(id, &town, &vehicle) != 0;
    }

private:
    void Close()
    {
        if (IsOpen())
        {
            EngineProtocol::GetApi().CloseTradeWindow(std::exchange(id, 0));
        }
    }

    std::int32_t id = 0;
};
