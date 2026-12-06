set(SFML_MIN_VERSION 2)
if(OPENCL_SDK_BUILD_VULKAN_SAMPLES)
  # Vulkan surface support in SFML requires 2.6 or newer
  set(SFML_MIN_VERSION 2.6)
endif()

if(NOT DEPENDENCIES_FORCE_DOWNLOAD AND NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/_deps/sfml-external-src")
  find_package(SFML ${SFML_MIN_VERSION}
    QUIET
    CONFIG
    COMPONENTS window graphics
  )
endif()

if(NOT (SFML_FOUND OR TARGET SFML::Graphics))
  if(NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/_deps/sfml-external-src")
    if(DEPENDENCIES_FORCE_DOWNLOAD)
      message(STATUS "DEPENDENCIES_FORCE_DOWNLOAD is ON. Fetching SFML.")
    else()
      message(STATUS "Fetching SFML.")
    endif()
    message(STATUS "Adding SFML subproject: ${CMAKE_CURRENT_BINARY_DIR}/_deps/sfml-external-src")
  endif()
  cmake_minimum_required(VERSION 3.11)
  include(FetchContent)
  set(SFML_BUILD_WINDOW ON CACHE BOOL "TRUE to build SFML's Window module. This setting is ignored, if the graphics module is built.")
  set(SFML_BUILD_GRAPHICS ON CACHE BOOL "TRUE to build SFML's Graphics module.")
  set(SFML_BUILD_AUDIO OFF CACHE BOOL "TRUE to build SFML's Audio module.")
  set(SFML_BUILD_NETWORK OFF CACHE BOOL "TRUE to build SFML's Network module.")
  FetchContent_Declare(
    sfml-external
    GIT_REPOSITORY      https://github.com/SFML/SFML.git
    GIT_TAG             2.6.2 # 65383d2b3948f805af55c9f8a4587ac72ec5981d1
    PATCH_COMMAND       ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_LIST_DIR}/CMakeLists.txt" "${CMAKE_CURRENT_BINARY_DIR}/_deps/sfml-external-src/src/SFML/Graphics/CMakeLists.txt"
  )
  FetchContent_MakeAvailable(sfml-external)
  set_target_properties(sfml-window sfml-graphics sfml-system
    PROPERTIES
      POSITION_INDEPENDENT_CODE ON
      RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}"
      ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}"
      LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}"
      INSTALL_RPATH "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}"
      FOLDER "Dependencies"
  )
  if((CMAKE_C_COMPILER_ID MATCHES "GNU") OR (CMAKE_C_COMPILER_ID MATCHES "Clang"))
    target_compile_options (sfml-window
      PRIVATE
        -Wno-implicit-fallthrough
        -Wno-sign-compare
        -Wno-unused-parameter)
    target_compile_options (sfml-graphics
      PRIVATE
        -Wno-implicit-fallthrough
        -Wno-unused-but-set-variable
        -Wno-unused-parameter)
    target_compile_options (sfml-system
      PRIVATE
        -Wno-implicit-fallthrough
        -Wno-maybe-uninitialized)
  endif()
endif()