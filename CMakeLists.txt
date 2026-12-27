cmake_minimum_required(VERSION 3.18)

project(VanitySearch LANGUAGES CXX)

# Default to Release build for single-config generators
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(VANITYSEARCH_ENABLE_GPU "Enable NVIDIA CUDA GPU acceleration" OFF)
option(VANITYSEARCH_BUILD_CLI  "Build the command-line executable (VanitySearch)" ON)
option(VANITYSEARCH_BUILD_GUI  "Build the wxWidgets desktop UI (VanitySearchGUI)" ON)

find_package(Threads REQUIRED)

# ---------------------------------------------------------------------------
# Shared core library (compiled once, linked into CLI and/or GUI)
# ---------------------------------------------------------------------------
set(VANITYSEARCH_CORE_SOURCES
  Base58.cpp
  Bech32.cpp
  Int.cpp
  IntGroup.cpp
  IntMod.cpp
  Point.cpp
  Random.cpp
  SECP256K1.cpp
  Timer.cpp
  Vanity.cpp
  Wildcard.cpp
  GPU/GPUGenerate.cpp
  hash/ripemd160.cpp
  hash/ripemd160_sse.cpp
  hash/sha256.cpp
  hash/sha256_sse.cpp
  hash/sha512.cpp
)

add_library(vanitysearch_core STATIC ${VANITYSEARCH_CORE_SOURCES})

target_include_directories(vanitysearch_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(UNIX)
  target_compile_options(vanitysearch_core
    PUBLIC
      $<$<COMPILE_LANGUAGE:CXX>:-m64 -mssse3 -Wno-write-strings -fno-strict-aliasing -include cstdint>
  )
endif()

target_link_libraries(vanitysearch_core
  PUBLIC
    Threads::Threads
)

# ---------------------------------------------------------------------------
# Optional CUDA GPU support
# ---------------------------------------------------------------------------
if(VANITYSEARCH_ENABLE_GPU)
  if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
    # Default to Pascal (GTX 1050 / sm_61); override with -DCMAKE_CUDA_ARCHITECTURES=<arch>
    set(CMAKE_CUDA_ARCHITECTURES 61 CACHE STRING "CUDA compute architectures")
  endif()

  if(NOT DEFINED CMAKE_CUDA_COMPILER AND DEFINED CUDAToolkit_ROOT AND EXISTS "${CUDAToolkit_ROOT}/bin/nvcc")
    set(CMAKE_CUDA_COMPILER "${CUDAToolkit_ROOT}/bin/nvcc" CACHE FILEPATH "CUDA compiler")
  endif()

  enable_language(CUDA)
  find_package(CUDAToolkit REQUIRED)

  # When CUDA host compiler (e.g. GCC 13) is older than the CXX compiler (e.g. GCC 15),
  # CMake adds the CUDA host compiler's lib/gcc/<ver> dir to the final link line, which
  # shadows the newer libstdc++ required by system libraries such as wxWidgets.
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CUDA_IMPLICIT_LINK_DIRECTORIES)
    set(_filtered_cuda_dirs "")
    foreach(_dir IN LISTS CMAKE_CUDA_IMPLICIT_LINK_DIRECTORIES)
      if(_dir MATCHES "/lib/gcc/" AND NOT _dir IN_LIST CMAKE_CXX_IMPLICIT_LINK_DIRECTORIES)
        message(STATUS "Excluding mismatched CUDA host lib dir from CXX link: ${_dir}")
      else()
        list(APPEND _filtered_cuda_dirs "${_dir}")
      endif()
    endforeach()
    set(CMAKE_CUDA_IMPLICIT_LINK_DIRECTORIES "${_filtered_cuda_dirs}")
  endif()

  target_sources(vanitysearch_core PRIVATE GPU/GPUEngine.cu)
  target_compile_definitions(vanitysearch_core PUBLIC WITHGPU)
  target_include_directories(vanitysearch_core PUBLIC ${CUDAToolkit_INCLUDE_DIRS})

  target_compile_options(vanitysearch_core
    PRIVATE
      $<$<COMPILE_LANGUAGE:CUDA>:-allow-unsupported-compiler -maxrregcount=0 --ptxas-options=-v -Xcompiler=-fPIC>
  )

  set_target_properties(vanitysearch_core PROPERTIES
    CUDA_SEPARABLE_COMPILATION OFF
    CUDA_RESOLVE_DEVICE_SYMBOLS ON
  )

  target_link_libraries(vanitysearch_core
    PUBLIC
      CUDA::cudart
  )
endif()

# ---------------------------------------------------------------------------
# CLI target: VanitySearch
# ---------------------------------------------------------------------------
if(VANITYSEARCH_BUILD_CLI)
  add_executable(VanitySearch main.cpp)
  target_link_libraries(VanitySearch PRIVATE vanitysearch_core)
endif()

# ---------------------------------------------------------------------------
# GUI target: VanitySearchGUI (wxWidgets)
# ---------------------------------------------------------------------------
if(VANITYSEARCH_BUILD_GUI)
  find_package(wxWidgets REQUIRED COMPONENTS core base)

  add_executable(VanitySearchGUI WIN32
    gui/VanityApp.cpp
    gui/MainFrame.cpp
    gui/ToolsDialog.cpp
  )

  target_include_directories(VanitySearchGUI
    PRIVATE
      ${wxWidgets_INCLUDE_DIRS}
  )

  target_compile_definitions(VanitySearchGUI
    PRIVATE
      ${wxWidgets_DEFINITIONS}
      $<$<CONFIG:Debug>:${wxWidgets_DEFINITIONS_DEBUG}>
  )

  if(wxWidgets_CXX_FLAGS)
    separate_arguments(_wx_cxx_flags UNIX_COMMAND "${wxWidgets_CXX_FLAGS}")
    target_compile_options(VanitySearchGUI PRIVATE ${_wx_cxx_flags})
  endif()

  target_link_libraries(VanitySearchGUI
    PRIVATE
      vanitysearch_core
      ${wxWidgets_LIBRARIES}
  )
endif()

# ---------------------------------------------------------------------------
# Build summary
# ---------------------------------------------------------------------------
message(STATUS "VanitySearch configuration:")
message(STATUS "  Build type : ${CMAKE_BUILD_TYPE}")
message(STATUS "  CUDA GPU   : ${VANITYSEARCH_ENABLE_GPU}")
if(VANITYSEARCH_ENABLE_GPU)
  message(STATUS "  CUDA arch  : ${CMAKE_CUDA_ARCHITECTURES}")
endif()
message(STATUS "  Build CLI  : ${VANITYSEARCH_BUILD_CLI}")
message(STATUS "  Build GUI  : ${VANITYSEARCH_BUILD_GUI}")
