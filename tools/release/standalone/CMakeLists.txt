# Construction autonome de lcdlln_release (release-client.yml) : sans vcpkg ni
# moteur, en une vingtaine de secondes. Mêmes sources que la cible du projet
# principal (src/launcher/CMakeLists.txt, tools/release/CMakeLists.txt).
cmake_minimum_required(VERSION 3.20)
project(lcdlln_release_standalone CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
enable_testing()
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../src/launcher launcher)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/.. release)
