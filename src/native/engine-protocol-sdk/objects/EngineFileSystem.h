// EngineFileSystem.h
//
// The engine's file system: every file the game reads goes through it, from its packs or the
// game folder, the textures too (a window layout's backimage, a model's textures). An extension
// can redirect a game file to a file of its own: whenever the engine opens the game's file for
// reading, it opens the extension's file instead and reads that under the game file's name.
// Nothing in the game folder or in the packs is changed.
//
//     // the main menu's buttons background, as the extension changed it
//     EngineFileSystem::Redirect("data\\if\\ico\\MainMenu\\menu_bkg.dds",
//                                "data\\extensions\\my-extension\\ui\\menu_bkg.dds");
//
// Names are relative to the game folder, in any case, with '\' or '/'. When the extension's file
// cannot be opened, the engine opens its own. The renderer keeps a texture it loaded under its
// name, so redirect a picture before the first window that shows it is made (e.g. when the
// extension starts).

#pragma once

#include <string>

class EngineFileSystem
{
public:
    EngineFileSystem() = delete;

    // The engine opens replacement whenever it opens name for reading. False when it cannot
    // (logged by EngineProtocol).
    static bool Redirect(const char* name, const char* replacement);
    // The file a Redirect - this extension's or another's - made the engine open in place of name; empty when name
    // is the engine's own file.
    static std::string GetRedirect(const char* name);
    // Name is the engine's own file again.
    static bool RemoveRedirect(const char* name) { return Redirect(name, nullptr); }
};
