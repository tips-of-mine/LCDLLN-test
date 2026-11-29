# lcdlln_release : outil de publication du client (CI uniquement, docs/LAUNCHER.md).
# Construit le stockage par empreinte (paquets + manifestes) relu par le launcher.
# Partage launcher_core (même code de décodage que le joueur) ; aucune dépendance
# au moteur ni à vcpkg.
add_executable(lcdlln_release ReleaseTool.cpp)
target_link_libraries(lcdlln_release PRIVATE launcher_core)
if(MSVC)
  target_compile_options(lcdlln_release PRIVATE /utf-8)
endif()
set_target_properties(lcdlln_release PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY         "${CMAKE_BINARY_DIR}/pkg/tools"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/pkg/tools"
  RUNTIME_OUTPUT_DIRECTORY_DEBUG   "${CMAKE_BINARY_DIR}/pkg/tools"
)
