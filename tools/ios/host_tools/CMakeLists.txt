# macOS builds of the two RT64 shader tools the iOS build runs on the Mac: file_to_c and spirv_cross_msl. Built by
# tools/ios/build_host_tools.sh into tmp/host-tools (docs/ios.md). RT64's own CMake for spirv_cross_msl writes into
# its source folder, so this builds the same sources from here instead.
cmake_minimum_required(VERSION 3.20)
project(rush2_ios_host_tools CXX)
set(CMAKE_CXX_STANDARD 17)
set(RT64 "${CMAKE_CURRENT_LIST_DIR}/../../../lib/rt64")

set(SPIRV_CROSS_CLI OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_SKIP_INSTALL ON CACHE BOOL "" FORCE)
add_subdirectory("${RT64}/src/contrib/spirv-cross" spirv-cross EXCLUDE_FROM_ALL)

add_executable(file_to_c "${RT64}/src/tools/file_to_c/file_to_c.cpp")
add_executable(spirv_cross_msl "${RT64}/src/tools/spirv_cross_msl/spirv_cross_msl.cpp")
target_include_directories(spirv_cross_msl PRIVATE "${RT64}/src/contrib/spirv-cross")
target_link_libraries(spirv_cross_msl PRIVATE spirv-cross-core spirv-cross-msl)
