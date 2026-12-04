# EngineProtocol

Modding base for Hard Truck Apocalypse / Ex Machina (Steam EN v1.03, hta.exe SHA-256
fe377d57...a5bd7; engine data also for Steam RU 1.02 and the Community Patch and Community Remaster
1.14). `engine-protocol.dll` knows the engine: it patches engine functions in memory
(hta.exe on disk is never changed), raises events, and loads mods ("extensions") from
`data\extensions` through a versioned C API. Mods are written against the SDK in
`src/native/engine-protocol-sdk` and never touch addresses themselves.

The co-op mod (`multiplayer-extension`, its own repository) is built on it and has this
repository as its git submodule `engine-protocol`.

## Layout
| Path | What it is |
|---|---|
| `src/native/` | The C++ part: the loader `input_di8.dll`, `engine-protocol.dll` and the SDK every extension links. See `src/native/README.md` (events, writing an extension, build). |
| `cmake/EngineProtocolExtension.cmake` | `engine_protocol_add_extension(...)`: how a mod builds its extension DLL with the SDK. |
| `src/game_files/engine/` | Engine data per game build (`*.toml`): every address and object layout EngineProtocol uses, and everything else found in the engine so far. Its header names the build and whether it is done. |
| `src/native/engine-types/` | The engine's classes as C++ structs (`hta::Vehicle`, ...): their known fields at their offsets, function table methods and constants, one header per class at the path of the game's own source file (`truxx/Server/Objects/Vehicle.h`), shared by `engine-protocol.dll` and the SDK. Written by `src/engine-types/generate_engine_types.py` from `src/engine-types/schema.toml` and the engine data (Python 3.11+; the build checks them), and checked against the running build's data file at startup (CONTRIBUTING.md, "Engine data and the API"). |
| `src/native/engine-protocol-analyzer/` | `engine-protocol-analyzer.exe`: the engine data file for another build of hta.exe, made from a done one (`src/native/README.md`, "Another game build"). |
| `CMakeLists.txt`, `CMakePresets.json`, `vcpkg.json`, `cmake/` | Build. |
| `generate_solution.bat`, `deploy_debug.bat`, `deploy.bat` | EngineProtocol on its own: `EngineProtocol.sln`, build + copy into the test games. |
| `CONTRIBUTING.md` | Rules for working on EngineProtocol. |

## Game folder changes (test copies `..\game`, `..\game2`)
- `input_di8.dll` = EngineProtocol's loader, `input_di8_orig.dll` = the game's own input plugin.
- `data\engine-protocol\engine-protocol.dll` (the loader loads it from there), `data\engine-protocol\engine\*.toml`:
  engine data; logs in `data\engine-protocol`.
- `data\extensions\*.dll`: the mods; each one's files and log in `data\extensions\<name>\`.
- No game file is changed: the game's scripts and maps stay as they are.

## Working on it
- **Together with the co-op** (the usual way): open the co-op's solution; EngineProtocol is the
  `engine-protocol` folder there (a submodule) and the solution folder `EngineProtocol`. Commits
  made there go to this repository.
- **On its own**: `generate_solution.bat`, then `EngineProtocol.sln`; `deploy_debug.bat` copies
  EngineProtocol (no extensions) into the test games.
