# Native part: EngineProtocol, its SDK and the loader.
#
#   engine-protocol-sdk        static library every module links (its own copy): the C API, the
#                              C++ extension base, listeners, engine objects, Lua, optional tools
#   engine-protocol-sdk-imgui  static library: the optional ImGui tool (links Dear ImGui)
#   engine-protocol.dll         patches the engine, raises the events, loads the extensions
#   input_di8.dll              the loader that takes the place of the game's input plugin
#
# Extensions are built by their own projects with engine_protocol_add_extension
# (cmake/EngineProtocolExtension.cmake).
#
# Includes are written relative to each module's folder (e.g. "objects/EngineVehicle.h").

# ---- common compiler settings ----------------------------------------------------------
add_library(engine-protocol-compiler-settings INTERFACE)
# C++20 for every target that links the SDK, an extension in a mod's own project too.
target_compile_features(engine-protocol-compiler-settings INTERFACE cxx_std_20)

target_compile_options(engine-protocol-compiler-settings INTERFACE /W4 /permissive- /utf-8)
target_compile_definitions(engine-protocol-compiler-settings INTERFACE
    WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)

# Debug code (inside #ifdef ENGINE_PROTOCOL_DEBUG): logs bad game object method calls
# (MethodCallCheck), where the game thread is during a frame of seconds (FrameStallSampler) and the
# landscape cells woken around pieces a level buried (LandscapeCellCheck).
# On in Debug builds (deploy_debug.bat), or with -DENGINE_PROTOCOL_DEBUG=ON.
option(ENGINE_PROTOCOL_DEBUG "Build engine-protocol.dll with its debug checks" OFF)
set(engine_protocol_debug_build $<OR:$<BOOL:${ENGINE_PROTOCOL_DEBUG}>,$<CONFIG:Debug>>)

# Libraries from vcpkg (vcpkg.json): pugixml reads the game's XML data, toml++ the data and
# settings files, Dear ImGui draws the optional overlay, Zydis decodes the engine's instructions
# (CodePatcher's moved code, engine-protocol-analyzer). A mod that has this project as a
# submodule lists them in its own vcpkg.json (vcpkg reads only the top project's) and finds
# them before add_subdirectory(engine-protocol), so their targets are visible to both.
foreach(package IN ITEMS pugixml tomlplusplus imgui zydis)
    if(NOT ${package}_FOUND)
        find_package(${package} CONFIG)
    endif()
endforeach()
if(NOT pugixml_FOUND OR NOT tomlplusplus_FOUND OR NOT imgui_FOUND OR NOT zydis_FOUND)
    message(FATAL_ERROR
        "pugixml / toml++ / imgui / Zydis not found. They come from vcpkg (vcpkg.json in the top project's folder):\n"
        "  CMAKE_TOOLCHAIN_FILE = ${CMAKE_TOOLCHAIN_FILE}\n"
        "  VCPKG_TOOLCHAIN      = ${VCPKG_TOOLCHAIN} (ON when vcpkg.cmake ran)\n"
        "  VCPKG_MANIFEST_MODE  = ${VCPKG_MANIFEST_MODE}\n"
        "  VCPKG_TARGET_TRIPLET = ${VCPKG_TARGET_TRIPLET}\n"
        "  VCPKG_INSTALLED_DIR  = ${VCPKG_INSTALLED_DIR}\n"
        "If VCPKG_TOOLCHAIN is empty this build folder was set up without vcpkg: run "
        "generate_solution.bat (it configures from scratch).")
endif()

# toml++ is used header-only and without exceptions (a data file that cannot be read is an error
# message, not a throw), so only its headers are taken from the package - not its compiled library.
get_target_property(tomlplusplus_include_directories tomlplusplus::tomlplusplus INTERFACE_INCLUDE_DIRECTORIES)
add_library(engine-protocol-toml INTERFACE)
target_include_directories(engine-protocol-toml INTERFACE ${tomlplusplus_include_directories})
target_compile_definitions(engine-protocol-toml INTERFACE TOML_HEADER_ONLY=1 TOML_EXCEPTIONS=0)

# ---- engine-protocol-sdk ----------------------------------------------------------------
set(engine_protocol_sdk_sources
    engine-protocol-sdk/EngineProtocol.cpp
    engine-protocol-sdk/EngineProtocol.h
    engine-protocol-sdk/EngineProtocolApi.h
    engine-protocol-sdk/data/VehiclePrototypes.cpp
    engine-protocol-sdk/data/VehiclePrototypes.h
    engine-protocol-sdk/listeners/EngineEvents.h
    engine-protocol-sdk/listeners/EngineListener.cpp
    engine-protocol-sdk/listeners/EngineListener.h
    engine-protocol-sdk/logging/Log.cpp
    engine-protocol-sdk/logging/Log.h
    engine-protocol-sdk/lua/GameLua.cpp
    engine-protocol-sdk/lua/GameLua.h
    engine-protocol-sdk/lua/LuaGame.cpp
    engine-protocol-sdk/lua/LuaGame.h
    engine-protocol-sdk/lua/LuaGameObject.cpp
    engine-protocol-sdk/lua/LuaGameObject.h
    engine-protocol-sdk/lua/LuaMath.cpp
    engine-protocol-sdk/lua/LuaMath.h
    engine-protocol-sdk/lua/LuaScript.cpp
    engine-protocol-sdk/lua/LuaScript.h
    engine-protocol-sdk/lua/LuaValue.h
    engine-protocol-sdk/lua/LuaVehicle.cpp
    engine-protocol-sdk/lua/LuaVehicle.h
    engine-protocol-sdk/math/MathTypes.h
    engine-protocol-sdk/objects/EngineClass.cpp
    engine-protocol-sdk/objects/EngineCharacters.h
    engine-protocol-sdk/objects/EngineApplication.h
    engine-protocol-sdk/objects/EngineClass.h
    engine-protocol-sdk/objects/EngineFileSystem.cpp
    engine-protocol-sdk/objects/EngineFileSystem.h
    engine-protocol-sdk/objects/GameDataOverrideSystem.cpp
    engine-protocol-sdk/objects/GameDataOverrideSystem.h
    engine-protocol-sdk/objects/EngineGame.cpp
    engine-protocol-sdk/objects/EngineGame.h
    engine-protocol-sdk/objects/EngineGun.cpp
    engine-protocol-sdk/objects/EngineGun.h
    engine-protocol-sdk/objects/EngineMemory.h
    engine-protocol-sdk/objects/EngineNpc.h
    engine-protocol-sdk/objects/EngineObject.cpp
    engine-protocol-sdk/objects/EngineObject.h
    engine-protocol-sdk/objects/EngineString.h
    engine-protocol-sdk/objects/EnginePhysicObject.h
    engine-protocol-sdk/objects/EnginePrototype.h
    engine-protocol-sdk/objects/EngineDynamicQuests.cpp
    engine-protocol-sdk/objects/EngineDynamicQuests.h
    engine-protocol-sdk/objects/EngineQuests.cpp
    engine-protocol-sdk/objects/EngineQuests.h
    engine-protocol-sdk/objects/EngineItemInfo.cpp
    engine-protocol-sdk/objects/EngineItemInfo.h
    engine-protocol-sdk/objects/PlayerVehicleControl.cpp
    engine-protocol-sdk/objects/PlayerVehicleControl.h
    engine-protocol-sdk/objects/EngineRadar.cpp
    engine-protocol-sdk/objects/EngineRadar.h
    engine-protocol-sdk/objects/EngineRepository.h
    engine-protocol-sdk/objects/EngineSceneObject.h
    engine-protocol-sdk/objects/EngineTexts.cpp
    engine-protocol-sdk/objects/EngineTexts.h
    engine-protocol-sdk/objects/EngineTown.cpp
    engine-protocol-sdk/objects/EngineTown.h
    engine-protocol-sdk/objects/EngineTradeWindow.h
    engine-protocol-sdk/objects/EngineTrigger.h
    engine-protocol-sdk/objects/EngineVehicle.cpp
    engine-protocol-sdk/objects/EngineVehicle.h
    engine-protocol-sdk/objects/EngineWindow.cpp
    engine-protocol-sdk/objects/EngineWindow.h
    engine-protocol-sdk/settings/ExtensionToolsTab.cpp
    engine-protocol-sdk/settings/ExtensionToolsTab.h
    engine-protocol-sdk/tools/EngineTool.h
    engine-protocol-sdk/tools/FramePacing.cpp
    engine-protocol-sdk/tools/FramePacing.h
    engine-protocol-sdk/tools/GameWindowCursor.cpp
    engine-protocol-sdk/tools/GameWindowCursor.h
    engine-protocol-sdk/tools/EngineProtocolScheduler.cpp
    engine-protocol-sdk/tools/EngineProtocolScheduler.h
    engine-protocol-sdk/tools/WindowFit.cpp
    engine-protocol-sdk/tools/WindowFit.h)
# The engine's classes as C++ types (engine-types/truxx/..., the game's own source tree), written by
# src/engine-types/generate_engine_types.py from schema.toml and the engine data files; the build fails when a
# written file is not what they make.
file(GLOB_RECURSE engine_types_headers CONFIGURE_DEPENDS engine-types/*.h)
list(APPEND engine_protocol_sdk_sources ${engine_types_headers})
add_library(engine-protocol-sdk STATIC ${engine_protocol_sdk_sources})
target_include_directories(engine-protocol-sdk PUBLIC engine-protocol-sdk engine-types)
find_package(Python3 3.11 COMPONENTS Interpreter)  # tomllib
if(Python3_Interpreter_FOUND)
    add_custom_target(engine-types-check
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../engine-types/generate_engine_types.py" --check
        COMMENT "Checking the engine types against schema.toml and the engine data files"
        VERBATIM)
    set_target_properties(engine-types-check PROPERTIES FOLDER "EngineProtocol")
    add_dependencies(engine-protocol-sdk engine-types-check)
else()
    message(WARNING "Python 3.11 or newer not found: the engine types (engine-types) are not checked against schema.toml")
endif()
target_link_libraries(engine-protocol-sdk PUBLIC engine-protocol-compiler-settings pugixml::pugixml winmm)  # winmm: FramePacing

set(engine_protocol_sdk_imgui_sources
    engine-protocol-sdk/tools/imgui/ImGuiProvider.cpp
    engine-protocol-sdk/tools/imgui/ImGuiProvider.h)
add_library(engine-protocol-sdk-imgui STATIC ${engine_protocol_sdk_imgui_sources})
target_link_libraries(engine-protocol-sdk-imgui PUBLIC engine-protocol-sdk imgui::imgui)

# ---- engine-protocol.dll -----------------------------------------------------------------
set(engine_protocol_sources
    engine-protocol/EngineProtocolMain.cpp
    engine-types/EngineTypesTable.cpp
    engine-protocol/protocol/Protocol.cpp
    engine-protocol/protocol/Protocol.h
    engine-protocol/engine/ApplicationHooks.cpp
    engine-protocol/engine/ApplicationHooks.h
    engine-protocol/engine/UnavoidableCommunityPatchInjection.cpp
    engine-protocol/engine/UnavoidableCommunityPatchInjection.h
    engine-protocol/engine/BreakableObjectHooks.cpp
    engine-protocol/engine/BreakableObjectHooks.h
    engine-protocol/engine/CinematicHooks.cpp
    engine-protocol/engine/CinematicHooks.h
    engine-protocol/engine/PhysicObjHooks.cpp
    engine-protocol/engine/PhysicObjHooks.h
    engine-protocol/engine/PhysicsIslands.cpp
    engine-protocol/engine/PhysicsIslands.h
    engine-protocol/engine/ItemInfo.cpp
    engine-protocol/engine/ItemInfo.h
    engine-protocol/engine/Radar.cpp
    engine-protocol/engine/Radar.h
    engine-protocol/engine/Radio.cpp
    engine-protocol/engine/Radio.h
    engine-protocol/engine/TargetInfo.cpp
    engine-protocol/engine/TargetInfo.h
    engine-protocol/engine/TownHooks.cpp
    engine-protocol/engine/TownHooks.h
    engine-protocol/engine/TownStorages.cpp
    engine-protocol/engine/TownStorages.h
    engine-protocol/engine/WorkshopHooks.cpp
    engine-protocol/engine/TradeWindow.cpp
    engine-protocol/engine/TradeWindow.h
    engine-protocol/engine/WorkshopHooks.h
    engine-protocol/engine/ObjectXml.cpp
    engine-protocol/engine/ObjectXml.h
    engine-protocol/engine/WorkshopService.cpp
    engine-protocol/engine/WorkshopService.h
    engine-protocol/engine/DrivingCamera.cpp
    engine-protocol/engine/DrivingCamera.h
    engine-protocol/engine/DynamicQuestHooks.cpp
    engine-protocol/engine/DynamicQuestHooks.h
    engine-protocol/engine/EngineHooks.cpp
    engine-protocol/engine/EngineHooks.h
    engine-protocol/engine/GameFiles.cpp
    engine-protocol/engine/GameFiles.h
    engine-protocol/engine/GameMemory.cpp
    engine-protocol/engine/GameMemory.h
    engine-protocol/engine/GameImpulseHooks.cpp
    engine-protocol/engine/ApplicationFocus.cpp
    engine-protocol/engine/ApplicationFocus.h
    engine-protocol/engine/DialogChoices.cpp
    engine-protocol/engine/DialogChoices.h
    engine-protocol/engine/Headless.cpp
    engine-protocol/engine/CrashFiles.cpp
    engine-protocol/engine/OnScreenCells.cpp
    engine-protocol/engine/InfectionZoneHooks.cpp
    engine-protocol/engine/InfectionZoneHooks.h
    engine-protocol/engine/BarricadeHooks.cpp
    engine-protocol/engine/BarricadeHooks.h
    engine-protocol/engine/BossHooks.cpp
    engine-protocol/engine/BossHooks.h
    engine-protocol/engine/StaticAutoGunHooks.cpp
    engine-protocol/engine/StaticAutoGunHooks.h
    engine-protocol/engine/Headless.h
    engine-protocol/engine/CrashFiles.h
    engine-protocol/engine/OnScreenCells.h
    engine-protocol/engine/GameImpulseHooks.h
    engine-protocol/engine/GunHooks.cpp
    engine-protocol/engine/GunHooks.h
    engine-protocol/engine/InputPlugin.cpp
    engine-protocol/engine/InputPlugin.h
    engine-protocol/engine/NpcTalk.cpp
    engine-protocol/engine/NpcTalk.h
    engine-protocol/engine/HudColors.cpp
    engine-protocol/engine/HudColors.h
    engine-protocol/engine/NavPoints.cpp
    engine-protocol/engine/NavPoints.h
    engine-protocol/engine/CaravanTeamHooks.cpp
    engine-protocol/engine/CaravanTeamHooks.h
    engine-protocol/engine/MapInfo.cpp
    engine-protocol/engine/MapInfo.h
    engine-protocol/engine/MapVisibility.cpp
    engine-protocol/engine/Shots.cpp
    engine-protocol/engine/Shots.h
    engine-protocol/engine/MapVisibility.h
    engine-protocol/engine/ParticleSplinters.cpp
    engine-protocol/engine/ParticleSplinters.h
    engine-protocol/engine/ObjContainerHooks.cpp
    engine-protocol/engine/ObjContainerHooks.h
    engine-protocol/engine/OptionsWindow.cpp
    engine-protocol/engine/OptionsWindow.h
    engine-protocol/engine/PlayerMoney.cpp
    engine-protocol/engine/PlayerMoney.h
    engine-protocol/engine/PlayerVehicle.cpp
    engine-protocol/engine/PlayerVehicle.h
    engine-protocol/engine/Quests.cpp
    engine-protocol/engine/Quests.h
    engine-protocol/engine/RelationshipHooks.cpp
    engine-protocol/engine/RelationshipHooks.h
    engine-protocol/engine/Renderer.cpp
    engine-protocol/engine/Renderer.h
    engine-protocol/engine/Inventory.cpp
    engine-protocol/engine/Inventory.h
    engine-protocol/engine/RepositoryHooks.cpp
    engine-protocol/engine/RepositoryHooks.h
    engine-protocol/engine/ScriptMessageBoxes.cpp
    engine-protocol/engine/ScriptMessageBoxes.h
    engine-protocol/engine/ScriptThreads.cpp
    engine-protocol/engine/ScriptThreads.h
    engine-protocol/engine/ServerHooks.cpp
    engine-protocol/engine/ServerHooks.h
    engine-protocol/engine/Story.cpp
    engine-protocol/engine/Story.h
    engine-protocol/engine/TeamHooks.cpp
    engine-protocol/engine/TeamHooks.h
    engine-protocol/engine/Texts.cpp
    engine-protocol/engine/Texts.h
    engine-protocol/engine/LocationHooks.cpp
    engine-protocol/engine/LocationHooks.h
    engine-protocol/engine/TriggerHooks.cpp
    engine-protocol/engine/TriggerHooks.h
    engine-protocol/engine/SavedGames.cpp
    engine-protocol/engine/SavedGames.h
    engine-protocol/engine/UserInterface.cpp
    engine-protocol/engine/UserInterface.h
    engine-protocol/engine/VehicleHooks.cpp
    engine-protocol/engine/VehicleHooks.h
    engine-protocol/engine/VehiclePartDamage.cpp
    engine-protocol/engine/VehiclePartDamage.h
    engine-protocol/engine/VehiclePartLoss.cpp
    engine-protocol/engine/VehiclePartLoss.h
    engine-protocol/engine/SettlementHooks.cpp
    engine-protocol/engine/SettlementHooks.h
    engine-protocol/engine/WanderersManagerHooks.cpp
    engine-protocol/engine/WanderersManagerHooks.h
    engine-protocol/engine/WeatherManagerHooks.cpp
    engine-protocol/engine/WeatherManagerHooks.h
    engine-protocol/engine/debug/AddressSpaceLog.cpp
    engine-protocol/engine/debug/AddressSpaceLog.h
    engine-protocol/engine/debug/CallStack.cpp
    engine-protocol/engine/debug/CallStack.h
    engine-protocol/engine/debug/FrameStallSampler.cpp
    engine-protocol/engine/debug/FrameStallSampler.h
    engine-protocol/engine/debug/LandscapeCellCheck.cpp
    engine-protocol/engine/debug/LandscapeCellCheck.h
    engine-protocol/engine/debug/MethodCallCheck.cpp
    engine-protocol/engine/debug/MethodCallCheck.h
    engine-protocol/extensions/ApiTable.cpp
    engine-protocol/extensions/ApiTable.h
    engine-protocol/extensions/EventDispatcher.cpp
    engine-protocol/extensions/EventDispatcher.h
    engine-protocol/extensions/ExtensionLoader.cpp
    engine-protocol/extensions/ExtensionLoader.h
    engine-protocol/extensions/SettingsRegistry.cpp
    engine-protocol/extensions/SettingsRegistry.h
    engine-protocol/extensions/ToolRegistry.cpp
    engine-protocol/extensions/ToolRegistry.h
    engine-protocol/memory/CodePatcher.cpp
    engine-protocol/memory/CodePatcher.h
    engine-protocol/memory/ScopedValue.h)
add_library(engine-protocol SHARED ${engine_protocol_sources})
target_include_directories(engine-protocol PRIVATE engine-protocol)
target_link_libraries(engine-protocol PRIVATE engine-protocol-sdk engine-protocol-toml Zydis::Zydis)
target_compile_definitions(engine-protocol PRIVATE $<${engine_protocol_debug_build}:ENGINE_PROTOCOL_DEBUG>)
# its log names the NOTES.md entry it was built from
engine_protocol_notes_version(engine-protocol ENGINE_PROTOCOL_NOTES_VERSION "${EngineProtocol_SOURCE_DIR}/NOTES.md")
set_target_properties(engine-protocol PROPERTIES PREFIX "" OUTPUT_NAME "engine-protocol")

# ---- input_di8.dll: the loader ----------------------------------------------------------
add_library(engine-protocol-loader SHARED loader/InputLoader.cpp)
target_include_directories(engine-protocol-loader PRIVATE engine-protocol-sdk)  # EngineProtocolApi.h only
target_link_libraries(engine-protocol-loader PRIVATE engine-protocol-compiler-settings)
target_link_libraries(engine-protocol-loader PRIVATE user32)
set_target_properties(engine-protocol-loader PROPERTIES PREFIX "" OUTPUT_NAME "input_di8")

# ---- engine-protocol-analyzer.exe: an engine data file for another build of hta.exe ------
# A console tool (engine-protocol-analyzer/main.cpp): from a done engine data file and its hta.exe
# it writes the file for another hta.exe, done = false, with the values a person has to check
# marked. It disassembles with Zydis.
set(engine_protocol_analyzer_sources
    engine-protocol-analyzer/CodeMatcher.cpp
    engine-protocol-analyzer/CodeMatcher.h
    engine-protocol-analyzer/EngineMapPorter.cpp
    engine-protocol-analyzer/EngineMapPorter.h
    engine-protocol-analyzer/ExecutableImage.cpp
    engine-protocol-analyzer/ExecutableImage.h
    engine-protocol-analyzer/main.cpp)
add_executable(engine-protocol-analyzer ${engine_protocol_analyzer_sources})
target_link_libraries(engine-protocol-analyzer PRIVATE
    engine-protocol-compiler-settings engine-protocol-toml Zydis::Zydis bcrypt)
set_target_properties(engine-protocol-analyzer PROPERTIES
    FOLDER "EngineProtocol"
    RUNTIME_OUTPUT_DIRECTORY "${ENGINE_PROTOCOL_OUTPUT_DIRECTORY}/bin")

# Show the same folders in the IDE's solution tree.
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES
    ${engine_protocol_sdk_sources} ${engine_protocol_sdk_imgui_sources} ${engine_protocol_sources}
    ${engine_protocol_analyzer_sources} loader/InputLoader.cpp)

# Compiled DLLs go to .cmake/bin (Visual Studio adds a Debug/Release subfolder).
set(engine_protocol_targets engine-protocol engine-protocol-loader engine-protocol-sdk engine-protocol-sdk-imgui)
set_target_properties(${engine_protocol_targets} PROPERTIES
    FOLDER "EngineProtocol"
    RUNTIME_OUTPUT_DIRECTORY "${ENGINE_PROTOCOL_OUTPUT_DIRECTORY}/bin"
    LIBRARY_OUTPUT_DIRECTORY "${ENGINE_PROTOCOL_OUTPUT_DIRECTORY}/bin"
    ARCHIVE_OUTPUT_DIRECTORY "${ENGINE_PROTOCOL_OUTPUT_DIRECTORY}/lib")

# ---- deploy: copy everything into the test game folders ---------------------------------
# Build the "deploy" target (in Rider / Visual Studio: build the "deploy" project) to compile the
# DLLs and copy, into each of ENGINE_PROTOCOL_DEPLOY_DIRECTORIES:
#   input_di8.dll                                         next to hta.exe
#   engine-protocol.dll -> data/engine-protocol
#   src/game_files/engine/*.toml -> data/engine-protocol/engine
#   src/game_files/ui/*.xml, *.dds -> data/engine-protocol/ui    (the Options' Extensions tab)
#   src/game_files/text/*.xml -> data/engine-protocol/text       (its texts, by id)
#   every extension of the build -> data/extensions       (engine_protocol_add_extension)
# The game must be closed, or the copy fails because Windows locks DLLs that are in use.
# input_di8_orig.dll must already be in each game folder. With ENGINE_PROTOCOL_DEPLOY_ON_BUILD=ON
# every normal build copies the DLLs as well. The environment variable
# ENGINE_PROTOCOL_DEPLOY_DIRECTORIES replaces the folders for one build (cmake/Deploy.cmake).
file(GLOB engine_data_files CONFIGURE_DEPENDS "${EngineProtocol_SOURCE_DIR}/src/game_files/engine/*.toml")
file(GLOB engine_ui_files CONFIGURE_DEPENDS
    "${EngineProtocol_SOURCE_DIR}/src/game_files/ui/*.xml"
    "${EngineProtocol_SOURCE_DIR}/src/game_files/ui/*.dds")
file(GLOB engine_text_files CONFIGURE_DEPENDS "${EngineProtocol_SOURCE_DIR}/src/game_files/text/*.xml")
set(deploy_commands)
engine_protocol_deploy_command(deploy_commands files "data/engine-protocol/engine" ${engine_data_files})
engine_protocol_deploy_command(deploy_commands files "data/engine-protocol/ui" ${engine_ui_files})
engine_protocol_deploy_command(deploy_commands files "data/engine-protocol/text" ${engine_text_files})
engine_protocol_deploy_command(deploy_commands file "data/engine-protocol/engine-protocol.dll" $<TARGET_FILE:engine-protocol>)
engine_protocol_deploy_command(deploy_commands file "input_di8.dll" $<TARGET_FILE:engine-protocol-loader>)
add_custom_target(engine-protocol-deploy
    ${deploy_commands}
    COMMENT "Copying input_di8.dll, engine-protocol.dll, the engine data and the interface layouts into the deploy's game folders"
    VERBATIM)
add_dependencies(engine-protocol-deploy engine-protocol engine-protocol-loader)

# "deploy" = EngineProtocol plus every extension added with engine_protocol_add_extension.
add_custom_target(deploy)
add_dependencies(deploy engine-protocol-deploy)
set_target_properties(engine-protocol-deploy deploy PROPERTIES FOLDER "deploy")

if(ENGINE_PROTOCOL_DEPLOY_ON_BUILD)
    set(library_commands)
    engine_protocol_deploy_command(library_commands file "data/engine-protocol/engine-protocol.dll" $<TARGET_FILE:engine-protocol>)
    add_custom_command(TARGET engine-protocol POST_BUILD ${library_commands} VERBATIM)
    set(loader_commands)
    engine_protocol_deploy_command(loader_commands file "input_di8.dll" $<TARGET_FILE:engine-protocol-loader>)
    add_custom_command(TARGET engine-protocol-loader POST_BUILD ${loader_commands} VERBATIM)
endif()
