// EngineTexts.h
//
// Texts in the player's language. The game keeps one table of id -> text for everything it
// shows, filled from its string files (one language per install). An extension puts its own
// texts into that table from its folder data\extensions\<name>\text:
//
//     text\en.xml   every id, in English (the fallback)
//     text\ru.xml   the ids in Russian; one it lacks stays English
//
// written like the game's string files, in windows-1251:
//
//     <?xml version="1.0" encoding="windows-1251" standalone="yes" ?>
//     <resource>
//         <string id="ep_mp_ChooseServer" value="Choose a server" />
//         <string id="ep_mp_HostingOnPort" value="Hosting on port %1s" />
//     </resource>
//
// Start the ids with "ep_" and the extension's short name ("ep_mp_": EngineProtocol,
// multiplayer-extension): an id the game has would replace its text.
// A window's layout file shows them by id: caption="^ep_mp_ChooseServer^". The code takes them with
// Get / Format:
//
//     EngineTexts::Add();                              // in Start: the game's language
//     line->SetText(EngineTexts::Get("ep_mp_ChooseServer"));
//     status = EngineTexts::Format("ep_mp_HostingOnPort", {std::to_string(port)});
//
// Only ids and their arguments travel between games (the network), never a shown text: each game
// shows them in its own language.

#pragma once

#include <initializer_list>
#include <string>
#include <string_view>

class EngineTexts
{
public:
    EngineTexts() = delete;

    // Puts the extension's texts into the game's table: en.xml, then language's file ("ru", ...;
    // empty: the game's language). False when the text folder has no en.xml (logged).
    static bool Add(std::string_view language = {});

    // The text of id; the id itself when there is none (so a missing one shows).
    static std::string Get(std::string_view id);
    // The text of id with "%1s" .. "%9s" replaced by arguments[0] .. [8] (as the game's
    // MsgPatterns.xml writes them).
    static std::string Format(std::string_view id, std::initializer_list<std::string_view> arguments);
    // True when the table has id.
    static bool Has(std::string_view id);

    // The language of the game's own texts: "ru" or "en".
    static std::string GetGameLanguage();
};
