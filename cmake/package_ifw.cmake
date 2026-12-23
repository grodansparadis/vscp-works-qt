# package_ifw.cmake
#
# Makes an offline installer with the Qt Installer Framework from a
# deployed install tree (Qt bundled):
#
#   cmake -DSOURCE_DIR=<repo> -DDATA_DIR=<install tree> -DOUTPUT=<installer>
#         [-DVERSION=26.12.22] [-DBINARYCREATOR=<path>] -P cmake/package_ifw.cmake
#
# DATA_DIR is what gets installed:
#   Windows: the install prefix (bin\vscp-works-qt.exe, from windeployqt)
#   macOS:   a folder with vscp-works-qt.app (from macdeployqt)
#   Linux:   the AppImage's AppDir (AppRun, usr/..., Qt bundled by linuxdeploy)
#
# OUTPUT is the installer to make. binarycreator adds .exe on Windows and
# .app (inside a .dmg if OUTPUT ends in .dmg) on macOS. On Linux it is a
# runnable file; .run is a good name.
#
# binarycreator is looked for in BINARYCREATOR, QTIFW_ROOT/bin, the Qt
# tools folder of install-qt-action (IQTA_TOOLS) and ~/Qt/Tools.

foreach(_v SOURCE_DIR DATA_DIR OUTPUT)
  if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
    message(FATAL_ERROR "package_ifw.cmake: give -D${_v}=...")
  endif()
endforeach()
if(NOT IS_DIRECTORY "${DATA_DIR}")
  message(FATAL_ERROR "package_ifw.cmake: no install tree at ${DATA_DIR}")
endif()

# The version of the sources
if(NOT DEFINED VERSION OR "${VERSION}" STREQUAL "")
  file(READ "${SOURCE_DIR}/src/version.h" _vh)
  string(REGEX MATCH "#define VSCPWORKS_DISPLAY_VERSION[ \t]+\"([^\"]+)\"" _ "${_vh}")
  set(VERSION "${CMAKE_MATCH_1}")
endif()
if("${VERSION}" STREQUAL "")
  message(FATAL_ERROR "package_ifw.cmake: unable to read the version from src/version.h")
endif()
string(TIMESTAMP RELEASE_DATE "%Y-%m-%d" UTC)

# binarycreator
if(NOT BINARYCREATOR)
  file(GLOB _ifw_bins
    "$ENV{QTIFW_ROOT}/bin"
    "$ENV{IQTA_TOOLS}/QtInstallerFramework/*/bin"
    "$ENV{HOME}/Qt/Tools/QtInstallerFramework/*/bin"
    "$ENV{USERPROFILE}/Qt/Tools/QtInstallerFramework/*/bin")
  list(SORT _ifw_bins ORDER DESCENDING) # the newest first
  find_program(BINARYCREATOR NAMES binarycreator binarycreator.exe HINTS ${_ifw_bins} NO_CACHE)
endif()
if(NOT BINARYCREATOR)
  message(FATAL_ERROR "package_ifw.cmake: binarycreator (Qt Installer Framework) not found. "
                      "Install it with the Qt online installer or aqt (tools_ifw), or give -DBINARYCREATOR=...")
endif()

if(CMAKE_HOST_WIN32)
  set(TARGET_DIR "@ApplicationsDirX64@/VSCP Works")
  set(ADMIN_TARGET_DIR "@ApplicationsDirX64@/VSCP Works")
  set(RUN_PROGRAM "@TargetDir@/bin/vscp-works-qt.exe")
  set(_app_icon "vscpworks.ico")
  if(NOT EXISTS "${DATA_DIR}/bin/vscp-works-qt.exe")
    message(FATAL_ERROR "package_ifw.cmake: ${DATA_DIR}/bin/vscp-works-qt.exe is missing")
  endif()
elseif(CMAKE_HOST_APPLE)
  set(TARGET_DIR "@ApplicationsDir@/VSCP Works")
  set(ADMIN_TARGET_DIR "@ApplicationsDir@/VSCP Works")
  set(RUN_PROGRAM "@TargetDir@/vscp-works-qt.app/Contents/MacOS/vscp-works-qt")
  set(_app_icon "vscpworks.icns")
  if(NOT EXISTS "${DATA_DIR}/vscp-works-qt.app")
    message(FATAL_ERROR "package_ifw.cmake: ${DATA_DIR}/vscp-works-qt.app is missing")
  endif()
else()
  set(TARGET_DIR "@HomeDir@/vscp-works-qt")
  set(ADMIN_TARGET_DIR "/opt/vscp-works-qt")
  set(RUN_PROGRAM "@TargetDir@/AppRun")
  set(_app_icon "")
  if(NOT EXISTS "${DATA_DIR}/AppRun" OR NOT EXISTS "${DATA_DIR}/usr/bin/vscp-works-qt")
    message(FATAL_ERROR "package_ifw.cmake: ${DATA_DIR} is not an AppDir (AppRun, usr/bin/vscp-works-qt)")
  endif()
endif()

# Work folder: config, and the package with its data
get_filename_component(_out_dir "${OUTPUT}" DIRECTORY)
if("${_out_dir}" STREQUAL "")
  set(_out_dir "${CMAKE_CURRENT_BINARY_DIR}")
endif()
set(_work "${_out_dir}/ifw-work")
set(_pkg "${_work}/packages/org.vscp.vscpworks")
file(REMOVE_RECURSE "${_work}")
file(MAKE_DIRECTORY "${_work}/config" "${_pkg}/meta" "${_pkg}/data")

configure_file("${SOURCE_DIR}/installer/config/config.xml.in" "${_work}/config/config.xml" @ONLY)
configure_file("${SOURCE_DIR}/installer/packages/org.vscp.vscpworks/meta/package.xml.in"
               "${_pkg}/meta/package.xml" @ONLY)
file(COPY "${SOURCE_DIR}/installer/packages/org.vscp.vscpworks/meta/installscript.qs" DESTINATION "${_pkg}/meta")
file(COPY "${SOURCE_DIR}/install/license.txt" DESTINATION "${_pkg}/meta")
file(COPY "${SOURCE_DIR}/icons/vscpworks.png" DESTINATION "${_work}/config")
# The logo needs a file of its own: binarycreator copies each name once
configure_file("${SOURCE_DIR}/icons/vscpworks.png" "${_work}/config/logo.png" COPYONLY)
if(_app_icon)
  file(COPY "${SOURCE_DIR}/icons/${_app_icon}" DESTINATION "${_work}/config")
endif()

# The files to install (file(COPY) keeps symbolic links, which the macOS
# frameworks need)
file(GLOB _data_items LIST_DIRECTORIES true "${DATA_DIR}/*")
file(COPY ${_data_items} DESTINATION "${_pkg}/data" USE_SOURCE_PERMISSIONS)
if(NOT CMAKE_HOST_WIN32 AND NOT CMAKE_HOST_APPLE AND NOT EXISTS "${_pkg}/data/vscpworks.png")
  file(COPY "${SOURCE_DIR}/icons/vscpworks.png" DESTINATION "${_pkg}/data")
endif()

message(STATUS "Making the VSCP Works ${VERSION} installer with ${BINARYCREATOR}")
execute_process(
  COMMAND "${BINARYCREATOR}" --offline-only
          -c "${_work}/config/config.xml"
          -p "${_work}/packages"
          "${OUTPUT}"
  RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
  message(FATAL_ERROR "package_ifw.cmake: binarycreator failed (${_rc})")
endif()
file(REMOVE_RECURSE "${_work}")
message(STATUS "Installer: ${OUTPUT}")
