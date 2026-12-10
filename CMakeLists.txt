# dirt2 - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(dirt2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Par défaut, construire le SDK depuis le sous-module du dépôt.
if (NOT REXSDK_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rexglue-sdk/CMakeLists.txt")
  set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rexglue-sdk")
endif ()

# NVIDIA DLSS : le SDK de NVIDIA n'est pas dans le dépôt (licence de NVIDIA). S'il a été téléchargé
# par tools\dlss\get-dlss.ps1, le SDK ReXGlue est compilé avec DLSS.
set(DIRT2_DLSS_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/dlss-sdk")
if (NOT REXGLUE_DLSS_SDK_DIR AND EXISTS "${DIRT2_DLSS_SDK_DIR}/LICENSE.accepted"
    AND EXISTS "${DIRT2_DLSS_SDK_DIR}/lib/Windows_x86_64/x64/nvsdk_ngx_d.lib")
  set(REXGLUE_DLSS_SDK_DIR "${DIRT2_DLSS_SDK_DIR}")
endif ()

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.13.1 REQUIRED CONFIG)
endif ()
rexglue_project(dirt2 OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(DIRT2_HOST_SOURCES src/dirt2_hooks.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(dirt2_common OBJECT ${DIRT2_HOST_SOURCES})
rexglue_setup_host_library(dirt2_common)

if (WIN32)
  add_executable(dirt2 WIN32 src/main.cpp src/menu/dirt2_menu.cpp)
else ()
  add_executable(dirt2 src/main.cpp src/menu/dirt2_menu.cpp)
endif ()

rexglue_setup_target(dirt2)
target_include_directories(dirt2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(dirt2 PRIVATE dirt2_common)

# Base de correspondances SDL (manettes PlayStation, Switch, génériques…), copiée à côté de l'exécutable.
add_custom_command(TARGET dirt2 POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/resources/gamecontrollerdb.txt"
          "$<TARGET_FILE_DIR:dirt2>/gamecontrollerdb.txt")

# Génération d'images AMD FSR : les DLL signées d'AMD (tools\fidelityfx\get-fidelityfx.ps1) et
# leur licence à côté de l'exécutable, si elles ont été téléchargées. Le SDK les charge à
# l'exécution : sans elles, l'option n'apparaît pas.
set(DIRT2_FIDELITYFX_BIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/fidelityfx-bin")
if (EXISTS "${DIRT2_FIDELITYFX_BIN_DIR}/amd_fidelityfx_framegeneration_dx12.dll")
  add_custom_command(TARGET dirt2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DIRT2_FIDELITYFX_BIN_DIR}/amd_fidelityfx_loader_dx12.dll"
            "${DIRT2_FIDELITYFX_BIN_DIR}/amd_fidelityfx_framegeneration_dx12.dll"
            "$<TARGET_FILE_DIR:dirt2>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DIRT2_FIDELITYFX_BIN_DIR}/license.md"
            "$<TARGET_FILE_DIR:dirt2>/amd_fidelityfx_LICENSE.md")
endif ()

# DLSS : la DLL de NVIDIA et sa licence à côté de l'exécutable.
if (REXGLUE_DLSS_SDK_DIR)
  add_custom_command(TARGET dirt2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${REXGLUE_DLSS_SDK_DIR}/lib/Windows_x86_64/rel/nvngx_dlss.dll"
            "$<TARGET_FILE_DIR:dirt2>/nvngx_dlss.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${REXGLUE_DLSS_SDK_DIR}/LICENSE.txt"
            "$<TARGET_FILE_DIR:dirt2>/nvngx_dlss_LICENSE.txt")
endif ()
