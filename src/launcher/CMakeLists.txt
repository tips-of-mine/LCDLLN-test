# Launcher / patcher du client (LAUNCHER.12-18, docs/LAUNCHER.md).
#
#  - launcher_core      : bibliothèque portable (SHA-256, codecs, manifeste, plan,
#                         installeur) — compilée partout, testée sous Linux ;
#  - launcher_core_tests: tests ctest du cœur (aucun réseau) ;
#  - lcdlln_launcher    : exécutable Windows (WinHTTP, CNG, Dear ImGui + Direct3D 11).
#
# Invariant : aucune dépendance à engine_core (le launcher n'embarque ni Vulkan ni
# le moteur) ; seules des API système Windows et Dear ImGui (déjà utilisée par le
# jeu) sont liées.

find_package(Threads REQUIRED)
# Racine du dépôt (les en-têtes s'incluent par chemin complet : "src/launcher/core/…").
get_filename_component(LCDLLN_LAUNCHER_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_library(launcher_core STATIC
  core/Sha256.cpp
  core/Codec.cpp
  core/Chunking.cpp
  core/Formats.cpp
  core/UpdatePlan.cpp
  core/Installer.cpp
  core/ServerStatus.cpp
)
target_include_directories(launcher_core PUBLIC ${LCDLLN_LAUNCHER_REPO_ROOT})
target_link_libraries(launcher_core PUBLIC Threads::Threads)
target_compile_features(launcher_core PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(launcher_core PRIVATE /W4 /utf-8 /permissive-)
else()
  target_compile_options(launcher_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(launcher_core_tests core/tests/LauncherCoreTests.cpp)
target_link_libraries(launcher_core_tests PRIVATE launcher_core)
if(MSVC)
  target_compile_options(launcher_core_tests PRIVATE /utf-8)
endif()
add_test(NAME launcher_core_tests COMMAND launcher_core_tests)

if(WIN32)
  # Dépôt de distribution et clé publique de signature des canaux (64 octets X‖Y en
  # hexadécimal). Renseignés par la CI (build-windows.yml) depuis le secret
  # LCDLLN_RELEASE_SIGNING_KEY ; vides = launcher de développement (pas de mise à jour).
  set(LCDLLN_RELEASE_REPO "tips-of-mine/LCDLLN-test" CACHE STRING "Dépôt GitHub hébergeant les releases du client")
  set(LCDLLN_RELEASE_PUBKEY_HEX "" CACHE STRING "Clé publique ECDSA P-256 (X||Y, 128 caractères hex) des fichiers de canal")

  # Dear ImGui : même source que le jeu (FetchContent imgui_lcdlln_fc, racine du
  # projet) ; backends Win32 + Direct3D 11 propres au launcher (pas de Vulkan).
  if(NOT IMGUI_DIR)
    message(FATAL_ERROR "lcdlln_launcher : IMGUI_DIR introuvable (FetchContent imgui_lcdlln_fc)")
  endif()
  add_library(imgui_launcher STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
  )
  target_include_directories(imgui_launcher PUBLIC "${IMGUI_DIR}" "${IMGUI_DIR}/backends")
  if(MSVC)
    target_compile_options(imgui_launcher PRIVATE /W0)
  endif()

  add_executable(lcdlln_launcher WIN32
    win/Main.cpp
    win/LauncherApp.cpp
    win/HttpClientWin.cpp
    win/CryptoWin.cpp
    win/NewsImages.cpp
    "${LCDLLN_LAUNCHER_REPO_ROOT}/game/data/icons/lcdlln_launcher.rc"
  )
  target_link_libraries(lcdlln_launcher PRIVATE launcher_core imgui_launcher
    d3d11 dxgi d3dcompiler winhttp bcrypt dwmapi shell32 gdi32 windowscodecs ole32)
  target_compile_definitions(lcdlln_launcher PRIVATE
    UNICODE _UNICODE
    LCDLLN_RELEASE_REPO="${LCDLLN_RELEASE_REPO}"
    LCDLLN_RELEASE_PUBKEY_HEX="${LCDLLN_RELEASE_PUBKEY_HEX}")
  if(MSVC)
    target_compile_options(lcdlln_launcher PRIVATE /W4 /utf-8 /permissive-)
    # wWinMain : point d'entrée Unicode.
    target_link_options(lcdlln_launcher PRIVATE /ENTRY:wWinMainCRTStartup)
  endif()
  set_target_properties(lcdlln_launcher PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY         "${CMAKE_BINARY_DIR}/pkg/launcher"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/pkg/launcher"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG   "${CMAKE_BINARY_DIR}/pkg/launcher"
  )
endif()
