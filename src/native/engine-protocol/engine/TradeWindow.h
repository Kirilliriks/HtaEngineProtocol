// TradeWindow.h
//
// The workshop exchange window on a stand-in window that is never shown, run by the window's own
// code ([workshop] trade-window-*). Open lists what the two trucks have as the window's opening
// lists it (trade-window-fill into the refreshed lists, which then become the opening's);
// GetPrice lists them again and sums both sides as the window's refresh does (trade-window-sum):
// what the workshop's side costs minus what the player's side fetches, each item at its town's
// price; Deal runs the game's exchange with the window, whose opening list gives the trunk items
// it sells. The player's truck is the one given while the window's code runs. A co-op host runs a
// client's exchange this way with the client's truck and the host's copies of the window's trucks.

#pragma once

#include <cstdint>

namespace Engine
{
    class TradeWindow
    {
    public:
        // A stand-in window for vehicle as the player's truck, the town's workshop, tradedObjectId
        // (the truck for sale, or the cabin or basket on the try-on truck: it gives the window's
        // kind, trade-window-kind-of) and tradeVehicleId (the truck for sale or the try-on truck),
        // listed as the window's opening lists it. Its id (above 0); 0 (logged) when something is
        // not what it should be. Game thread.
        static std::int32_t Open(std::uintptr_t town, std::uintptr_t vehicle, std::int32_t tradedObjectId,
                                 std::int32_t tradeVehicleId);
        // What that trade costs now, with vehicle as the player's truck (below 0: the player gets
        // money). False when there is no such window, or an item has no price. Game thread.
        static bool GetPrice(std::int32_t id, std::uintptr_t vehicle, std::int32_t& price);
        // The window's deal on vehicle, as the window's "deal" runs it: a cabin or basket the
        // exchange with its try-on truck (Workshop::ExchangePartWith, the try-on truck deleted), a
        // truck the truck deal (Workshop::ExchangeTruck); the trunk items sold are those of the
        // window's opening list. No money changes. False (logged) when there is no such window or
        // the game's deal did not do it. Game thread.
        static bool Deal(std::int32_t id, std::uintptr_t town, std::uintptr_t vehicle);
        // The window's lists emptied by its own code (trade-window-clear-items) and the window
        // given up. Game thread.
        static void Close(std::int32_t id);
    };
}
