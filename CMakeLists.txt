cmake_minimum_required(VERSION 3.20)
project(chess-engine C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()
if(MINGW)
  add_link_options(-static) # So the programs run on PCs without GCC.
endif()

# The rules of chess, used by the program, the tests, and later the Unity game.
add_library(chess STATIC
  src/attacks.cpp src/position.cpp src/movegen.cpp src/perft.cpp src/evaluate.cpp src/search.cpp src/game.cpp src/uci.cpp)
find_package(Threads REQUIRED)
target_link_libraries(chess PUBLIC Threads::Threads)
target_include_directories(chess PUBLIC src)

# The same, as one file that Unity can load.
set_target_properties(chess PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
add_library(chess-plugin SHARED src/plugin.cpp)
target_link_libraries(chess-plugin PRIVATE chess)
set_target_properties(chess-plugin PROPERTIES OUTPUT_NAME chess_plugin PREFIX "" CXX_VISIBILITY_PRESET hidden)
if(WIN32)
  add_custom_command(TARGET chess-plugin POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:chess-plugin> ${CMAKE_SOURCE_DIR}/unity/Assets/Plugins/chess_plugin.dll)
endif()

add_executable(chess-cli src/main.cpp src/play.cpp)
target_link_libraries(chess-cli PRIVATE chess)

enable_testing()
add_executable(chess-tests tests/tests.cpp)
target_link_libraries(chess-tests PRIVATE chess)
add_executable(plugin-tests tests/plugin_tests.c)
target_link_libraries(plugin-tests PRIVATE chess-plugin)
add_test(NAME plugin COMMAND plugin-tests)
add_test(NAME rules COMMAND chess-tests rules)
add_test(NAME perft COMMAND chess-tests perft)
add_test(NAME search COMMAND chess-tests search)
add_test(NAME uci COMMAND chess-tests uci)
add_test(NAME games COMMAND chess-tests games)
add_custom_target(deep COMMAND chess-tests deep USES_TERMINAL) # Too slow for every ctest run.
