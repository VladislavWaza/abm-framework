cmake_minimum_required(VERSION 3.14)
project(abm-framework VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
  add_compile_options(/W4 /WX)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

option(WITH_EXAMPLES "Build examples" OFF)
option(WITH_TESTS "Build tests" OFF)

include(FetchContent)

FetchContent_Declare(
  entt
  GIT_REPOSITORY https://github.com/skypjack/entt.git
  GIT_TAG v3.13.0
)

FetchContent_MakeAvailable(entt)

add_subdirectory(src/abm-framework)

if(WITH_EXAMPLES)
  add_subdirectory(examples)
endif()

if(WITH_TESTS)
  enable_testing()

  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
  )

  set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  # Third-party code must not fail the build under the global -Werror.
  if(NOT MSVC)
    foreach(_target gtest gtest_main)
      if(TARGET ${_target})
        target_compile_options(${_target} PRIVATE -Wno-error)
      endif()
    endforeach()
  endif()

  add_subdirectory(test)
endif()