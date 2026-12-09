cmake_minimum_required(VERSION 3.16)
project(BerthingPi VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(OCPN_ROOT "" CACHE PATH "OpenCPN Release_5.14.2 source directory")

find_path(OCPN_INCLUDE_DIR
  NAMES ocpn_plugin.h
  PATHS
    "${OCPN_ROOT}/include"
    "${OCPN_ROOT}/build/include"
)

if(NOT OCPN_INCLUDE_DIR)
  message(FATAL_ERROR
    "ocpn_plugin.h was not found. Set OCPN_ROOT to the OpenCPN "
    "Release_5.14.2 source directory or set OCPN_INCLUDE_DIR directly.")
endif()

# 配置阶段直接拒绝非 API 1.22 头文件，避免误用其他 OpenCPN 版本。
file(STRINGS "${OCPN_INCLUDE_DIR}/ocpn_plugin.h" _ocpn_api_major
  REGEX "^#define +API_VERSION_MAJOR +1")
file(STRINGS "${OCPN_INCLUDE_DIR}/ocpn_plugin.h" _ocpn_api_minor
  REGEX "^#define +API_VERSION_MINOR +22")
if(NOT _ocpn_api_major OR NOT _ocpn_api_minor)
  message(FATAL_ERROR "BerthingPi requires the OpenCPN 5.14.2 Plugin API 1.22 header.")
endif()

# Windows 插件需要与 OpenCPN 5.14.2 同版本构建的导入库。
if(WIN32 AND NOT OCPN_LIBRARY)
  find_library(OCPN_LIBRARY
    NAMES opencpn libopencpn.dll.a
    PATHS
      "${OCPN_ROOT}/build/Release"
      "${OCPN_ROOT}/build/lib/Release"
      "${OCPN_ROOT}/build"
  )
endif()

if(WIN32 AND NOT OCPN_LIBRARY)
  message(FATAL_ERROR
    "The OpenCPN import library was not found. Set OCPN_LIBRARY to the "
    "opencpn.lib (MSVC) or libopencpn.dll.a (MinGW) built from Release_5.14.2.")
endif()

find_package(wxWidgets 3.2 COMPONENTS base core aui adv net xml html REQUIRED)
include(${wxWidgets_USE_FILE})

add_library(berthingpi SHARED
  berthingpi.h
  berthingpi.cpp
  berthingpi_pi.h
  berthingpi_pi.cpp
)

target_include_directories(berthingpi PRIVATE
  "${OCPN_INCLUDE_DIR}"
  ${wxWidgets_INCLUDE_DIRS}
)

target_compile_definitions(berthingpi PRIVATE MAKING_PLUGIN)

if(MSVC)
  target_compile_definitions(berthingpi PRIVATE
    __MSVC__
    _CRT_NONSTDC_NO_DEPRECATE
    _CRT_SECURE_NO_DEPRECATE
  )
  target_compile_options(berthingpi PRIVATE /permissive- /utf-8)
endif()

if(WIN32)
  set_target_properties(berthingpi PROPERTIES PREFIX "" OUTPUT_NAME "berthingpi_pi")
endif()

target_link_libraries(berthingpi PRIVATE ${wxWidgets_LIBRARIES})
if(OCPN_LIBRARY)
  target_link_libraries(berthingpi PRIVATE "${OCPN_LIBRARY}")
endif()

# 后续 Android 交叉编译时需改用 OpenCPN Android 工具链、共享库后缀和窗口适配，
# 不能直接复用 Windows 的 opencpn.lib 或桌面版 wxWidgets 二进制。
