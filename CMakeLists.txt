cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
project(GDDoom VERSION 0.1.0 LANGUAGES C CXX)

include(FetchContent)
FetchContent_Declare(doomgeneric
    GIT_REPOSITORY https://github.com/ozkl/doomgeneric.git
    GIT_TAG master)
FetchContent_GetProperties(doomgeneric)
if(NOT doomgeneric_POPULATED)
    FetchContent_Populate(doomgeneric)
endif()

file(GLOB DOOM_SRC ${doomgeneric_SOURCE_DIR}/doomgeneric/*.c)
list(FILTER DOOM_SRC EXCLUDE REGEX "doomgeneric_[a-z0-9_]+\\.c$|i_sdl|i_allegro")

add_library(doomcore STATIC ${DOOM_SRC} src/bridge.c)
target_include_directories(doomcore PRIVATE ${doomgeneric_SOURCE_DIR}/doomgeneric)
# музыку из s_sound.c отправляем в наш синтезатор
set(MUSIC_HOOKS "")
foreach(f RegisterSong UnRegisterSong PlaySong StopSong PauseSong ResumeSong SetMusicVolume
        GetSfxLumpNum StartSound UpdateSoundParams StopSound SoundIsPlaying)
    list(APPEND MUSIC_HOOKS I_${f}=gd_${f})
endforeach()
set_source_files_properties(${doomgeneric_SOURCE_DIR}/doomgeneric/s_sound.c
    PROPERTIES COMPILE_DEFINITIONS "${MUSIC_HOOKS}")
# Doom не должен закрывать всю игру через exit()
target_compile_definitions(doomcore PRIVATE exit=gddoom_exit)
set_target_properties(doomcore PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(${PROJECT_NAME} SHARED src/main.cpp src/music.cpp)
target_include_directories(${PROJECT_NAME} PRIVATE ${doomgeneric_SOURCE_DIR}/doomgeneric)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "GEODE_SDK is not set")
endif()
add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
target_link_libraries(${PROJECT_NAME} doomcore)
setup_geode_mod(${PROJECT_NAME})
