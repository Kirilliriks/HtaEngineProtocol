// GameDataOverrideSystem.h
//
// An extension's override folder, data\extensions\<name>\override: its data folder stands for the
// game's data folder, each file there replaces the game's file at the same path under it. The rest of
// the override folder is the extension's own (e.g. multiplayer-extension's triggers_map.toml: how it
// handles some of the game's triggers).
//
//     data\extensions\my-extension\override\data\maps\r3m1\camera_paths.xml
//         replaces data\maps\r3m1\camera_paths.xml
//     data\extensions\my-extension\override\data\if\ico\MainMenu\menu_bkg.dds
//         replaces data\if\ico\MainMenu\menu_bkg.dds
//
// The game's texts are files per language (data\if\strings\*.xml), so one of its texts is replaced
// by id, not by file: the extension's text\override\en.xml, ru.xml, ... (as its own text folder,
// see EngineTexts) hold only game ids with the extension's text, put into the game's text table
// over the game's own, in the game's language.
//
//     <string id="Belong_1100_abb" value="Caravan" />   (text\override\en.xml)
//
// EngineExtension applies it before the extension's Start, so a replaced picture is in place before
// the first window shows it: each file is an EngineFileSystem::Redirect, the engine opens it
// whenever it opens the game's file, from the game folder or its packs. Nothing of the game is
// changed, and the game's files are its own again when the extension stops.
//
// Only the files that replace a game file belong in override\data; what the extension adds (its own
// layouts, texts, pictures, under names the game does not have) stays in the rest of its folder. Two
// extensions that replace the same file: the one started last is opened.

#pragma once

#include <string>
#include <vector>

class GameDataOverrideSystem
{
public:
    GameDataOverrideSystem() = delete;

    static constexpr const char* FolderName = "override";
    static constexpr const char* DataFolderName = "data";  // in FolderName: the game's data folder's files
    // The extension's own panes, frames and backgrounds: frames\<the game's frames file's name>, a file of that
    // form holding only new names (they cannot go into override: a build has one frames file, the
    // extension's are added to it). The merged file is what the engine opens.
    static constexpr const char* FramesFolderName = "frames";
    static constexpr const char* TextFolderName = "text\\override";  // the game's text ids

    // Redirects every file of the extension's override\data folder (none: nothing) and puts the texts
    // of its text\override folder into the game's table. The number of files redirected; each is logged.
    static int Apply();
    // A window's pane of the extension's frames is found only if they were added before the interface read
    // the file: Apply is early enough, as the engine reads it after the input plugin's start.
    static bool AddFrames();
    // The replaced files are the game's own again (the texts stay: the table keeps no old text).
    static void Remove();

private:
    static inline std::vector<std::string> replacedNames;
};
