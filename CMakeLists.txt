cmake_minimum_required(VERSION 3.16)
project(project_x C)

set(CMAKE_C_STANDARD 99)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

# ---------------------------------------------------------------- CPU core
# Interpreter only: the executable contains no game code or data and installs the game from the
# user's WHDLoad archive on first run - it can be built and shared freely.
set(CORE_SRC src/amiga.c src/interp.c src/core_interp_only.c src/whdload.c)

add_library(ri_core STATIC ${CORE_SRC} src/saves.c src/platform.c src/install.c src/smooth.c)
target_include_directories(ri_core PUBLIC src)
if(NOT MSVC)
  target_link_libraries(ri_core PUBLIC m)
endif()
if(WIN32)
  target_link_libraries(ri_core PUBLIC comdlg32 winmm)
endif()

# synthetic speed test (no game code) - run by the CI workflow
add_executable(ri_bench test/bench.c)
target_link_libraries(ri_bench PRIVATE ri_core)

# headless validator / batch runner (no SDL needed)
add_executable(px_headless src/main_headless.c)
target_link_libraries(px_headless PRIVATE ri_core)

# ---------------------------------------------------------------- the game
find_package(SDL2 CONFIG)
if(SDL2_FOUND)
  add_executable(ProjectX src/main_sdl.c src/menu.c src/gpu.c)
  if(TARGET SDL2::SDL2)
    target_link_libraries(ProjectX PRIVATE ri_core SDL2::SDL2)
  else()
    target_include_directories(ProjectX PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(ProjectX PRIVATE ri_core ${SDL2_LIBRARIES})
  endif()
  if(WIN32)
    # GUI program (no console window); SDL2main supplies WinMain
    set_target_properties(ProjectX PROPERTIES WIN32_EXECUTABLE TRUE)
    if(TARGET SDL2::SDL2main)
      target_link_libraries(ProjectX PRIVATE SDL2::SDL2main)
    endif()
    if(TARGET SDL2::SDL2)
      get_target_property(_sdl_type SDL2::SDL2 TYPE)
      if(_sdl_type STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET ProjectX POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL2::SDL2> $<TARGET_FILE_DIR:ProjectX>)
      endif()
    endif()
  endif()
else()
  message(WARNING "SDL2 not found: only px_headless will be built. Set SDL2_DIR to SDL2's cmake folder.")
endif()
