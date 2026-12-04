# Deploy.cmake - copies one built file or folder into every game folder of a deploy. Run by the
# deploy targets (src/native/CMakeLists.txt, EngineProtocolExtension.cmake), not by hand:
#   cmake -DDIRECTORIES=<game folders, separated by |> -DSOURCE=<file or folder>
#         -DDESTINATION=<path in the game folder> -DKIND=file|folder|files -P Deploy.cmake
#   file:   SOURCE is copied to <game>/DESTINATION (the new name included)
#   folder: SOURCE's files and subfolders are copied into <game>/DESTINATION, except a settings
#           file (*.toml at SOURCE's top) the game already has: the player's settings stay
#   files:  SOURCE is a list of files (separated by |), copied into <game>/DESTINATION
# The environment variable ENGINE_PROTOCOL_DEPLOY_DIRECTORIES (game folders separated by ;), when
# set, takes the place of the configured folders for that build (deploy_test_field_debug.bat).
# A folder without hta.exe is skipped: nothing is copied into a game that is not there. An empty
# SOURCE copies nothing (an extension deployed from Debug builds only, in another build).

if(DEFINED ENV{ENGINE_PROTOCOL_DEPLOY_DIRECTORIES})
    file(TO_CMAKE_PATH "$ENV{ENGINE_PROTOCOL_DEPLOY_DIRECTORIES}" directories)
else()
    string(REPLACE "|" ";" directories "${DIRECTORIES}")
endif()
string(REPLACE "|" ";" sources "${SOURCE}")
if(sources STREQUAL "")
    return()
endif()

foreach(game_directory IN LISTS directories)
    if(game_directory STREQUAL "")
        continue()
    endif()
    if(NOT EXISTS "${game_directory}/hta.exe")
        message(STATUS "Skipped ${game_directory}: no hta.exe there")
        continue()
    endif()
    set(destination "${game_directory}/${DESTINATION}")
    if(KIND STREQUAL "file")
        get_filename_component(destination_folder "${destination}" DIRECTORY)
        file(MAKE_DIRECTORY "${destination_folder}")
        set(command copy_if_different ${sources} "${destination}")
    elseif(KIND STREQUAL "folder")
        file(GLOB_RECURSE folder_files RELATIVE "${sources}" "${sources}/*")
        foreach(folder_file IN LISTS folder_files)
            if(folder_file MATCHES "^[^/]*\\.toml$" AND EXISTS "${destination}/${folder_file}")
                continue()
            endif()
            get_filename_component(folder_file_directory "${destination}/${folder_file}" DIRECTORY)
            file(MAKE_DIRECTORY "${folder_file_directory}")
            file(COPY_FILE "${sources}/${folder_file}" "${destination}/${folder_file}" RESULT copy_result
                 ONLY_IF_DIFFERENT)
            if(NOT copy_result EQUAL 0)
                message(FATAL_ERROR "Could not copy ${folder_file} into ${destination}: ${copy_result}")
            endif()
        endforeach()
        continue()
    else()
        file(MAKE_DIRECTORY "${destination}")
        set(command copy_if_different ${sources} "${destination}")
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E ${command} RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Could not copy ${SOURCE} into ${destination} (a game still running locks its DLLs)")
    endif()
endforeach()
