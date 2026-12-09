# DiRT2Recomp.exe : builder et lanceur du jeu pour les joueurs.
# Se compile avec la même chaîne que le jeu (preset win-amd64-standalone ou Visual Studio).
cmake_minimum_required(VERSION 3.25)
project(dirt2_builder LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# CRT statique : l'exécutable ne dépend d'aucun redistribuable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../thirdparty/rexglue-sdk/thirdparty/imgui"
    CACHE PATH "Sources de Dear ImGui")

add_executable(dirt2_builder WIN32
  src/main.cpp
  src/builder.cpp
  src/core/gdfx.cpp
  src/core/game_check.cpp
  src/core/sha1.cpp
  src/win/process.cpp
  src/resources.rc
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
  ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)
set_target_properties(dirt2_builder PROPERTIES OUTPUT_NAME "DiRT2Recomp")
target_include_directories(dirt2_builder PRIVATE src ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_compile_definitions(dirt2_builder PRIVATE UNICODE _UNICODE IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(dirt2_builder PRIVATE d3d11 dxgi d3dcompiler comdlg32 shell32 ole32 dwmapi)
# Le manifeste vient de src/resources.rc (DPI, UTF-8, contrôles communs) : pas de second manifeste
# généré par CMake, sinon lld-link refuse la ressource en double.
if (MSVC OR CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
  target_link_options(dirt2_builder PRIVATE "LINKER:/MANIFEST:NO")
endif ()
