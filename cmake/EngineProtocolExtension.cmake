# engine_protocol_add_extension(<name> <sources>...)
#
# Builds <name>.dll as an EngineProtocol extension: links engine-protocol-sdk, writes the DLL to
# the same output folder as engine-protocol.dll, and adds it to the "deploy" target, which copies
# it into data/extensions of every ENGINE_PROTOCOL_DEPLOY_DIRECTORIES game folder (also after
# every build with ENGINE_PROTOCOL_DEPLOY_ON_BUILD=ON). Link anything else the extension needs
# (engine-protocol-toml, engine-protocol-sdk-imgui, ...) with target_link_libraries as usual.
#
# A mod has EngineProtocol as the git submodule "engine-protocol" and calls, after
# add_subdirectory(engine-protocol):
#     engine_protocol_add_extension(my-extension MyExtension.cpp ...)
# With DEBUG_DEPLOY_ONLY first among the sources the deploy copies it only from a Debug build (a
# test extension that a Release build's games, and build.zip, never get):
#     engine_protocol_add_extension(my-tests DEBUG_DEPLOY_ONLY MyTests.cpp ...)

# engine_protocol_deploy_command(<variable> <kind> <destination> <source>...)
#
# Appends to <variable> the COMMAND that copies <source> into every game folder of the deploy:
# kind file (one file, to <destination> with its new name), folder (a folder's contents into
# <destination>) or files (the files into <destination>); see cmake/Deploy.cmake.

set(ENGINE_PROTOCOL_DEPLOY_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/Deploy.cmake" CACHE INTERNAL "The deploy targets' copy script")

function(engine_protocol_deploy_command variable kind destination)
    string(REPLACE ";" "|" directories "${ENGINE_PROTOCOL_DEPLOY_DIRECTORIES}")
    string(REPLACE ";" "|" sources "${ARGN}")
    set(${variable} ${${variable}}
        COMMAND ${CMAKE_COMMAND} "-DDIRECTORIES=${directories}" "-DSOURCE=${sources}"
            "-DDESTINATION=${destination}" "-DKIND=${kind}" -P "${ENGINE_PROTOCOL_DEPLOY_SCRIPT}"
        PARENT_SCOPE)
endfunction()

function(engine_protocol_add_extension name)
    cmake_parse_arguments(PARSE_ARGV 1 extension "DEBUG_DEPLOY_ONLY" "" "")
    add_library(${name} SHARED ${extension_UNPARSED_ARGUMENTS})
    target_link_libraries(${name} PRIVATE engine-protocol-sdk)
    set_target_properties(${name} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${name}"
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"   # static, like EngineProtocol
        RUNTIME_OUTPUT_DIRECTORY "${ENGINE_PROTOCOL_OUTPUT_DIRECTORY}/bin"
        LIBRARY_OUTPUT_DIRECTORY "${ENGINE_PROTOCOL_OUTPUT_DIRECTORY}/bin"
        ARCHIVE_OUTPUT_DIRECTORY "${ENGINE_PROTOCOL_OUTPUT_DIRECTORY}/lib")

    set(deploy_commands)
    set(deployed_file $<TARGET_FILE:${name}>)
    if(extension_DEBUG_DEPLOY_ONLY)
        set(deployed_file $<$<CONFIG:Debug>:$<TARGET_FILE:${name}>>)  # (empty: Deploy.cmake copies nothing)
    endif()
    engine_protocol_deploy_command(deploy_commands file "data/extensions/${name}.dll" ${deployed_file})
    add_custom_target(${name}-deploy
        ${deploy_commands}
        COMMENT "Copying ${name}.dll into data/extensions of the deploy's game folders"
        VERBATIM)
    add_dependencies(${name}-deploy ${name})
    add_dependencies(deploy ${name}-deploy)
    set_target_properties(${name}-deploy PROPERTIES FOLDER "deploy")

    if(ENGINE_PROTOCOL_DEPLOY_ON_BUILD)
        add_custom_command(TARGET ${name} POST_BUILD ${deploy_commands} VERBATIM)
    endif()
endfunction()

# engine_protocol_add_extension_files(<name> <directory>)
#
# Adds the files of <directory> (window layouts, default settings, ...) to the extension <name>:
# the "deploy" target copies them, with their subfolders, into data/extensions/<name> of every
# ENGINE_PROTOCOL_DEPLOY_DIRECTORIES game folder (also after every build with
# ENGINE_PROTOCOL_DEPLOY_ON_BUILD=ON), where EngineProtocol::GetDataDirectory() points. Files the
# extension writes there itself (its log, settings it saves) are not touched.
#     engine_protocol_add_extension_files(my-extension ${CMAKE_CURRENT_SOURCE_DIR}/game_files)

function(engine_protocol_add_extension_files name directory)
    set(deploy_commands)
    engine_protocol_deploy_command(deploy_commands folder "data/extensions/${name}" "${directory}")
    add_custom_target(${name}-files-deploy
        ${deploy_commands}
        COMMENT "Copying the files of ${name} into data/extensions/${name} of the deploy's game folders"
        VERBATIM)
    add_dependencies(deploy ${name}-files-deploy)
    set_target_properties(${name}-files-deploy PROPERTIES FOLDER "deploy")

    if(ENGINE_PROTOCOL_DEPLOY_ON_BUILD)
        add_custom_command(TARGET ${name} POST_BUILD ${deploy_commands} VERBATIM)
    endif()
endfunction()

# engine_protocol_notes_version(<target> <definition> <notes file>)
#
# Defines <definition> for <target> as the newest "## vNNN" entry of <notes file> (its last one,
# e.g. "v162"; "unknown" without one), so the module can write in its log which change it was
# built from. Editing the notes file reconfigures the build.
#     engine_protocol_notes_version(my-extension MY_EXTENSION_NOTES_VERSION ${PROJECT_SOURCE_DIR}/NOTES.md)
#     constexpr std::string_view Version = "1.0.0 (" MY_EXTENSION_NOTES_VERSION ")";

function(engine_protocol_notes_version target definition notes_file)
    set(notes_version "unknown")
    if(EXISTS "${notes_file}")
        file(STRINGS "${notes_file}" entries REGEX "^## v[0-9]+")
        if(entries)
            list(GET entries -1 newest_entry)
            string(REGEX MATCH "^## (v[0-9]+)" ignored "${newest_entry}")
            set(notes_version "${CMAKE_MATCH_1}")
        endif()
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${notes_file}")
    endif()
    target_compile_definitions(${target} PRIVATE ${definition}="${notes_version}")
endfunction()
