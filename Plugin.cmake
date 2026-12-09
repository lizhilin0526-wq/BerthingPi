# BerthingPi 的 ShipDriver 构建配置，由 GitHub Actions 覆盖到模板根目录。
# 工作流只构建本地产物，不上传 Cloudsmith；模板要求仓库标识非空。
set(OCPN_TEST_REPO "local/berthingpi" CACHE STRING "Local artifact only; upload is disabled")
set(OCPN_BETA_REPO "local/berthingpi" CACHE STRING "Local artifact only; upload is disabled")
set(OCPN_RELEASE_REPO "local/berthingpi" CACHE STRING "Local artifact only; upload is disabled")

set(PKG_NAME BerthingPi)
set(PKG_VERSION 1.0.0)
set(PKG_PRERELEASE "")

set(DISPLAY_NAME BerthingPi)
set(PLUGIN_API_NAME BerthingPi)
set(PKG_SUMMARY "Berthing aid and short-term motion trend estimation")
set(PKG_DESCRIPTION [=[
BerthingPi provides a single berth reference line, true-scale vessel geometry,
bow/stern/pivot distances, lateral and closing speeds, and a simplified 10/20/30
second motion prediction. It supports HDT, HDG, HDM and ROT input.

Berthing aid estimate only. Not a substitute for lookout, pilotage or ECDIS.
Accuracy depends on GNSS/PPU, wind, current and tugs.
]=])
set(PKG_IS_OPEN_SOURCE "yes")

# 在线构建时自动使用实际仓库地址和所有者，不写入虚构的作者信息。
if(DEFINED ENV{GITHUB_REPOSITORY_OWNER})
  set(PKG_AUTHOR "$ENV{GITHUB_REPOSITORY_OWNER}")
else()
  set(PKG_AUTHOR "BerthingPi")
endif()
if(DEFINED ENV{GITHUB_REPOSITORY})
  set(PKG_HOMEPAGE "$ENV{GITHUB_SERVER_URL}/$ENV{GITHUB_REPOSITORY}")
else()
  set(PKG_HOMEPAGE "https://github.com")
endif()
set(PKG_INFO_URL "${PKG_HOMEPAGE}")

set(BERTHINGPI_SOURCE_DIR "${CMAKE_SOURCE_DIR}/../BerthingPi")
set(SRC
    "${BERTHINGPI_SOURCE_DIR}/berthingpi.h"
    "${BERTHINGPI_SOURCE_DIR}/berthingpi.cpp"
    "${BERTHINGPI_SOURCE_DIR}/berthingpi_pi.h"
    "${BERTHINGPI_SOURCE_DIR}/berthingpi_pi.cpp"
)

set(PKG_API_LIB api-22)

macro(late_init)
  # OpenCPN 插件加载器只扫描 *_pi.dll，不能使用 BerthingPi.dll。
  set_target_properties(${PACKAGE_NAME} PROPERTIES OUTPUT_NAME "berthingpi_pi")
  if(MSVC)
    target_compile_definitions(${PACKAGE_NAME} PRIVATE MAKING_PLUGIN __MSVC__)
    target_compile_options(${PACKAGE_NAME} PRIVATE /utf-8)
  endif()
endmacro()

# BerthingPi 只使用 OpenCPN API 与 wxWidgets，不添加额外插件库。
macro(add_plugin_libraries)
endmacro()
