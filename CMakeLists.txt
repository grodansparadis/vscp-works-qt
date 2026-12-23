# CMakeLists.txt
#
# Build instructions for VSCP Works.
#
# Copyright (c) 2000-2026 Åke Hedman, Grodans Paradis AB
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
# 
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
# 
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.


cmake_minimum_required(VERSION 3.31)
project(vscp-works-qt LANGUAGES CXX C)

include(CTest)

option(USE_SSL "Use SSL" TRUE)

## --- C++14 build flags ---
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# MSVC compiler options
if(MSVC)
  add_compile_options(/W3 /Zc:__cplusplus)
endif()

# Generate position-independent code (-fPIC on UNIX)
#set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# --- System Libraries ---
include(GNUInstallDirs) 

# Added extensions for curl lib find
list(APPEND CMAKE_FIND_LIBRARY_SUFFIXES ".dll.a" ".a")

#if (DEFINED QT_PATH)
#file(TO_CMAKE_PATH "$ENV{QT_ROOT_DIR}" QT_PATH)
#message(STATUS "QT_ROOT_DIR = $ENV{QT_ROOT_DIR}")
#endif()

if(MSVC)
	add_definitions(-D_CRT_SECURE_NO_WARNINGS)
  add_definitions(-DWIN32_LEAN_AND_MEANS)
  add_definitions(-DVCPKG_TARGET_TRIPLET=x64-windows)
  add_definitions(-D_SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)
  add_definitions(-D_SILENCE_ALL_MS_EXT_DEPRECATION_WARNINGS)
  set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
  set(LIBS_SYSTEM ws2_32)
#  add_compile_options(-Wl,-subsystem,windows)
elseif(UNIX)
  set(LIBS_SYSTEM c stdc++)
endif()

if (MSVC)
  # use precompiled headers
  set (CMAKE_AUTOMOC_MOC_OPTIONS "-bpch.h ")
endif()

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(REQUIRED_QT_VERSION "6.8.1")

# set the module path
set(CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake/modules)

# qt -   
find_package(Qt6 ${REQUIRED_QT_VERSION} REQUIRED COMPONENTS Widgets Core Network Qml Charts Quick SerialBus SerialPort Help Bluetooth)
qt_standard_project_setup()

# pthreads
set (THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# openssl
find_package(OpenSSL REQUIRED)

#set(TS_FILES vscp-works-qt_en_150.ts)

# Windows Libs
if (MSVC)
  message("Windows build")
  #include(g:/akhe/development/vcpkg/scripts/buildsystems/vcpkg.cmake)
  
  # pthread
  find_package(PThreads4W REQUIRED)
  #find_package(pthread REQUIRED)

  # Paho MQTT
  #find_package(eclipse-paho-mqtt-c CONFIG REQUIRED)
  #get_target_property(PAHO_INCLUDE_DIR eclipse-paho-mqtt-c::paho-mqtt3cs INTERFACE_INCLUDE_DIRECTORIES)
  #get_target_property(PAHO_LIBRARIES eclipse-paho-mqtt-c::paho-mqtt3cs INTERFACE_LINK_LIBRARIES)

  # Moongose
  #find_package(unofficial-mongoose CONFIG REQUIRED)

  # Mosquitto lib
  #find_package(mosquitto REQUIRED)
  include(FindMosquitto)

  # SQLite3
  #find_package(unofficial-sqlite3 CONFIG REQUIRED)

  # Expat C library
  find_package(expat CONFIG REQUIRED)

  # dlfcn
  find_package(dlfcn-win32 CONFIG REQUIRED)
else()
  # expat
  include(FindEXPAT)
  find_package(EXPAT REQUIRED)
  include_directories(${EXPAT_INCLUDE_DIRS})
  # paho
  #include(Findpaho-mqtt)
  # Mosquitto lib
  include(FindMosquitto)
endif()

find_package(CURL REQUIRED) 
IF(CURL_FOUND)
  message(STATUS Found cURL)
  INCLUDE_DIRECTORIES(${CURL_INCLUDE_DIR})
  SET(requiredlibs ${requiredlibs} ${CURL_LIBRARIES} )
ELSE(CURL_FOUND)
  MESSAGE(FATAL_ERROR "Could not find the CURL library.")
ENDIF(CURL_FOUND)

# ---- Third party sources via FetchContent (no git submodules) ----
include(FetchContent)

set(VSCP_FETCH_CONTENT_OPTIONS
  # Populate the sources without adding their CMake projects to this build.
  SOURCE_SUBDIR "__sources_only__"
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(
  vscp
  # Pinned to VSCP master with the TCP client keep-the-line-open options
  # (reconnect with backoff and TCP keepalive), Level II register read/write (full Level II
  # node configuration), the arm64 millisecond clock fix, measurement unit conversion and float
  # measurement values MSB first, the TCP/IP empty receive queue fix (polling
  # no longer waits 2 s per poll), the safe MDF load/save and full MDF
  # specification support, the register read/write fix and the ws1/ws2
  # websocket clients, the TCP/IP answers with a receive callback set (node
  # configuration register reads) and MDF locations without a scheme, the interface list rows (on top of the
  # receive filters for the CANAL, SocketCAN and MQTT clients, the Windows
  # pthread.h fix, the Level II driver client, binary mode authenticated
  # encryption and UDP/multicast require-encryption). Only a handful of VSCP
  # source files are compiled directly into vscp-works-qt, so a pinned source
  # tarball is used to avoid cloning the full repository history and its
  # submodules.
  # Get URL_HASH with:
  # curl -sL https://codeload.github.com/grodansparadis/vscp/tar.gz/<commit> | sha256sum
  URL https://codeload.github.com/grodansparadis/vscp/tar.gz/d1e6b5274a2a8118892eebbce1cb401b86d24ed1
  URL_HASH SHA256=8e4aea37c91f0385aa4779e061d38f043bd58ecca09ac38f851d120781a28daf
  ${VSCP_FETCH_CONTENT_OPTIONS}
)
FetchContent_MakeAvailable(vscp)

# nlohmann-json, spdlog, mustache and maddy are fetched with the exact pins
# used by the VSCP project itself so the versions always match the VSCP
# sources. Defines VSCP_NLOHMANN_INCLUDE_DIR, VSCP_SPDLOG_INCLUDE_DIR,
# VSCP_MUSTACHE_INCLUDE_DIR and VSCP_MADDY_INCLUDE_DIR.
include("${vscp_SOURCE_DIR}/cmake/VSCPDependencies.cmake")

# vscp-ble: VSCP over Bluetooth LE frame codecs (E1, A2, F1, G1, L0) for the
# Bluetooth LE session window. C99 sources compiled in with the OpenSSL
# AES-CCM backend. Get URL_HASH with:
# curl -sL https://codeload.github.com/grodansparadis/vscp-ble/tar.gz/<commit> | sha256sum
FetchContent_Declare(
  vscp_ble
  URL https://codeload.github.com/grodansparadis/vscp-ble/tar.gz/764b22f3850ac2dd124f743038ed5d24ee141a89
  URL_HASH SHA256=2d6df0885732764e72ef7c08e4ba6cdb9bafd535aa5035805a4c416ebc285e1c
  ${VSCP_FETCH_CONTENT_OPTIONS}
)
FetchContent_MakeAvailable(vscp_ble)
set(VSCP_BLE_SOURCES
  ${vscp_ble_SOURCE_DIR}/src/vscp-ble-common.c
  ${vscp_ble_SOURCE_DIR}/src/vscp-ble-counter.c
  ${vscp_ble_SOURCE_DIR}/src/vscp-ble-e1.c
  ${vscp_ble_SOURCE_DIR}/src/vscp-ble-l0.c
  ${vscp_ble_SOURCE_DIR}/src/vscp-ble-a2.c
  ${vscp_ble_SOURCE_DIR}/src/vscp-ble-f1.c
  ${vscp_ble_SOURCE_DIR}/src/vscp-ble-g1.c
  ${vscp_ble_SOURCE_DIR}/src/vscp-ble-crypto-openssl.c
)

# SQLite amalgamation, pinned to 3.55.0. Get URL_HASH with:
# curl -sL https://www.sqlite.org/<year>/sqlite-amalgamation-<version>.zip | sha256sum
FetchContent_Declare(
  sqlite3
  URL https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip
  URL_HASH SHA256=c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782
  ${VSCP_FETCH_CONTENT_OPTIONS}
)
FetchContent_MakeAvailable(sqlite3)

# QtKeychain keeps connection passwords and keys in the OS keyring
# (Secret Service / GNOME Keyring or KWallet on Linux, Credential Manager on
# Windows, Keychain on macOS). Built as a static library. BSD-3-Clause.
FetchContent_Declare(
  qtkeychain
  URL https://codeload.github.com/frankosterfeld/qtkeychain/tar.gz/refs/tags/0.18.0
  URL_HASH SHA256=837af59f2b950760a73eff81ccae817f7d3051183b447438dc610bb984a41691
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  EXCLUDE_FROM_ALL
)
set(BUILD_WITH_QT6 ON CACHE BOOL "QtKeychain: build with Qt 6" FORCE)
set(BUILD_TRANSLATIONS OFF CACHE BOOL "QtKeychain: no translations" FORCE)
set(BUILD_TEST_APPLICATION OFF CACHE BOOL "QtKeychain: no test application" FORCE)
# QtKeychain 0.17 and later store Windows Credential Manager entries under a
# new name that includes the service. Keep the old naming so passwords and
# keys saved by earlier VSCP Works releases can still be read.
set(USE_COMPAT_NAMING_SCHEME ON CACHE BOOL "QtKeychain: Windows pre 0.17 entry names" FORCE)
if(UNIX AND NOT APPLE)
  # GNOME Keyring (and other Secret Service keyrings) need libsecret.
  # Without it only KWallet works and other desktops fall back to an
  # owner only file.
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(VSCPWORKS_LIBSECRET QUIET libsecret-1)
  endif()
  if(VSCPWORKS_LIBSECRET_FOUND)
    set(LIBSECRET_SUPPORT ON CACHE BOOL "QtKeychain: libsecret support" FORCE)
  else()
    set(LIBSECRET_SUPPORT OFF CACHE BOOL "QtKeychain: libsecret support" FORCE)
    message(WARNING "libsecret-1 development files not found (Debian/Ubuntu: libsecret-1-dev). "
                    "Passwords and keys can then only be stored in KWallet, otherwise in an owner only file.")
  endif()
endif()
set(_vscpworks_build_shared_libs ${BUILD_SHARED_LIBS})
set(BUILD_SHARED_LIBS OFF)
# Keep QtKeychain's own unit tests out of this project's ctest run
set(_vscpworks_build_testing ${BUILD_TESTING})
set(BUILD_TESTING OFF)
FetchContent_MakeAvailable(qtkeychain)
set(BUILD_TESTING ${_vscpworks_build_testing})
set(BUILD_SHARED_LIBS ${_vscpworks_build_shared_libs})
# Static library: the export macro must not be dllimport on Windows
target_compile_definitions(qt6keychain PUBLIC QT6KEYCHAIN_STATIC_DEFINE)

set(SOCKETCAN_SOURCES)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  list(APPEND SOCKETCAN_SOURCES
    ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-socketcan.h
    ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-socketcan.cpp
  )
endif()

qt_add_executable(${PROJECT_NAME}
  src/vscpworks.qrc
  src/main.cpp
  src/mainwindow.cpp
  src/mainwindow.h
  src/filedownloader.h
  src/filedownloader.cpp

  src/cdlgnewconnection.ui
  src/cdlgnewconnection.h
  src/cdlgnewconnection.cpp

  src/cdlgmainsettings.ui
  src/cdlgmainsettings.h
  src/cdlgmainsettings.cpp

  src/cdlgconnsettingscanal.ui
  src/cdlgconnsettingscanal.h
  src/cdlgconnsettingscanal.cpp

  src/cdlgconnsettingstcpip.ui
  src/cdlgconnsettingstcpip.h
  src/cdlgconnsettingstcpip.cpp

  src/cdlgconnsettingssocketcan.ui
  src/cdlgconnsettingssocketcan.h
  src/cdlgconnsettingssocketcan.cpp

  src/cdlgsocketcanflags.ui
  src/cdlgsocketcanflags.h
  src/cdlgsocketcanflags.cpp

  src/cdlgconnsettingsmqtt.ui
  src/cdlgconnsettingsmqtt.h
  src/cdlgconnsettingsmqtt.cpp

  src/cdlgmqttpublish.ui
  src/cdlgmqttpublish.h
  src/cdlgmqttpublish.cpp

  src/cdlgmqttaddescape.ui
  src/cdlgmqttaddescape.h
  src/cdlgmqttaddescape.cpp

  src/cdlgmqttsubscribe.ui
  src/cdlgmqttsubscribe.h
  src/cdlgmqttsubscribe.cpp

  src/cdlgconnsettingsws1.ui
  src/cdlgconnsettingsws1.h
  src/cdlgconnsettingsws1.cpp

  src/cdlgconnsettingsws2.ui
  src/cdlgconnsettingsws2.h
  src/cdlgconnsettingsws2.cpp

  src/cdlgconnsettingsudp.ui
  src/cdlgconnsettingsudp.h
  src/cdlgconnsettingsudp.cpp

  src/cdlgconnsettingsmulticast.ui
  src/cdlgconnsettingsmulticast.h
  src/cdlgconnsettingsmulticast.cpp
  src/cdlgconnsettingslevel2.ui
  src/cdlgconnsettingslevel2.h
  src/cdlgconnsettingslevel2.cpp
  src/keyvalidation.h
  src/secretstore.h
  src/secretstore.cpp

  src/cdlgknownguid.ui
  src/cdlgknownguid.h
  src/cdlgknownguid.cpp
  src/cdlgnameguids.h
  src/cdlgnameguids.cpp

  src/cdlglevel1filter.ui
  src/cdlglevel1filter.h
  src/cdlglevel1filter.cpp

  src/cdlglevel1filterwizard.ui
  src/cdlglevel1filterwizard.h
  src/cdlglevel1filterwizard.cpp

  src/cdlglevel2filter.ui
  src/cdlglevel2filter.h
  src/cdlglevel2filter.cpp

  src/cdlgcanfilter.ui
  src/cdlgcanfilter.h
  src/cdlgcanfilter.cpp

  src/cdlgtls.ui
  src/cdlgtls.h
  src/cdlgtls.cpp  

  src/cfrmsession.h
  src/cfrmsession.cpp
  src/cfrmmeasurementview.h
  src/cfrmmeasurementview.cpp
  src/cfrmmqttexplorer.h
  src/cfrmmqttexplorer.cpp
  src/cfrmrawcansession.h
  src/cfrmrawcansession.cpp
  src/canalcanbusdevice.h
  src/canalcanbusdevice.cpp
  src/rawcanconn.h
  src/rawcanconn.cpp
  src/cdlgconnsettingsrawcan.h
  src/cdlgconnsettingsrawcan.cpp
  src/cfrmblesession.h
  src/cfrmblesession.cpp
  src/cdlgconnsettingsble.h
  src/cdlgconnsettingsble.cpp
  src/cfrmrs232session.h
  src/cfrmrs232session.cpp
  src/cdlgconnsettingsrs232.h
  src/cdlgconnsettingsrs232.cpp
  src/rs232terminal.h
  src/rs232terminal.cpp
  src/rs232xmodem.h
  src/rs232xmodem.cpp
  src/rs232zmodem.h
  src/rs232zmodem.cpp
  src/rs232kermit.h
  src/rs232kermit.cpp
  src/explorerstyle.h
  src/explorerstyle.cpp
  src/cfrmvscplinktest.h
  src/cfrmvscplinktest.cpp
  src/cfrmregistertest.h
  src/cfrmregistertest.cpp
  src/cfrmmdftest.h
  src/cfrmmdftest.cpp

  src/vscpworks.h
  src/vscpworks.cpp
  
  src/canalconfigwizard.h
  src/canalconfigwizard.cpp

  src/cdlglogviewer.ui
  src/cdlglogviewer.h
  src/cdlglogviewer.cpp

  src/eventlistmodel.h
  src/eventlistmodel.cpp

  src/cfrmnodeconfig.h
  src/cfrmnodeconfig.cpp
  src/cfrmnodeconfig.ui

  src/cdlgeditdm.ui
  src/cdlgeditdm.h
  src/cdlgeditdm.cpp

  src/cdlgactionparam.ui
  src/cdlgactionparam.h
  src/cdlgactionparam.cpp

  src/cfrmnodescan.h
  src/cfrmnodescan.cpp
  src/cfrmnodescan.ui

  src/cdlgeditguid.ui
  src/cdlgeditguid.h
  src/cdlgeditguid.cpp

  src/cdlgsensorindex.ui
  src/cdlgsensorindex.h
  src/cdlgsensorindex.cpp

  src/cdlgeditsensorindex.ui
  src/cdlgeditsensorindex.h
  src/cdlgeditsensorindex.cpp

  src/cdlgtxedit.ui
  src/cdlgtxedit.h
  src/cdlgtxedit.cpp

  src/ctxevent.h
  src/ctxevent.cpp

  src/sessionfilter.h
  src/sessionfilter.cpp

  src/cdlgsessionfilter.ui
  src/cdlgsessionfilter.h
  src/cdlgsessionfilter.cpp

  src/cdlgeditsessionfilter.ui
  src/cdlgeditsessionfilter.h
  src/cdlgeditsessionfilter.cpp

  src/cdlgselectclass.ui
  src/cdlgselectclass.h
  src/cdlgselectclass.cpp

  src/cdlgselectguid.ui
  src/cdlgselectguid.h
  src/cdlgselectguid.cpp

  src/cdlgselectobid.ui
  src/cdlgselectobid.h
  src/cdlgselectobid.cpp

  src/cdlgselectdata.ui
  src/cdlgselectdata.h
  src/cdlgselectdata.cpp

  src/cdlgselectdatasize.ui
  src/cdlgselectdatasize.h
  src/cdlgselectdatasize.cpp

  src/cdlgselectdatacoding.ui
  src/cdlgselectdatacoding.h
  src/cdlgselectdatacoding.cpp

  src/cdlgselectmeasurementvalue.ui
  src/cdlgselectmeasurementvalue.h
  src/cdlgselectmeasurementvalue.cpp

  src/cdlgselectpriority.ui
  src/cdlgselectpriority.h
  src/cdlgselectpriority.cpp

  src/cdlgselecttimestamp.ui
  src/cdlgselecttimestamp.h
  src/cdlgselecttimestamp.cpp

  src/cdlgselectunit.ui
  src/cdlgselectunit.h
  src/cdlgselectunit.cpp

  src/cdlgselectsensorindex.ui
  src/cdlgselectsensorindex.h
  src/cdlgselectsensorindex.cpp

  src/cdlgselectdate.ui
  src/cdlgselectdate.h
  src/cdlgselectdate.cpp

  src/cdlgselectconstraint.ui
  src/cdlgselectconstraint.h
  src/cdlgselectconstraint.cpp

  src/widgetgraph.h
  src/widgetgraph.cpp

  src/xyseries.h
  src/xyseries.cpp

  src/cdlgdatepicker.ui
  src/cdlgdatepicker.cpp 
  src/cdlgdatepicker.h 

  src/cfrmmdf.ui
  src/cfrmmdf.h
  src/cfrmmdf.cpp

  src/cdlgmdfmodule.ui
  src/cdlgmdfmodule.cpp 
  src/cdlgmdfmodule.h 

  src/cdlgmdfdescription.ui
  src/cdlgmdfdescription.cpp
  src/cdlgmdfdescription.h

  src/cdlgmdfinfourl.ui
  src/cdlgmdfinfourl.cpp
  src/cdlgmdfinfourl.h

  src/cdlgeditmap.ui
  src/cdlgeditmap.cpp
  src/cdlgeditmap.h

  src/cdlgmdfmanufacturer.ui
  src/cdlgmdfmanufacturer.cpp
  src/cdlgmdfmanufacturer.h

  src/cdlgmdfcontact.ui
  src/cdlgmdfcontact.cpp 
  src/cdlgmdfcontact.h

  src/cdlgmdfcontactlist.ui
  src/cdlgmdfcontactlist.cpp 
  src/cdlgmdfcontactlist.h

  src/cdlgmdfbootloader.ui
  src/cdlgmdfbootloader.cpp 
  src/cdlgmdfbootloader.h

  src/cdlgmdffilepicture.ui
  src/cdlgmdffilepicture.cpp 
  src/cdlgmdffilepicture.h

  src/cdlgmdffilevideo.ui
  src/cdlgmdffilevideo.cpp 
  src/cdlgmdffilevideo.h

  src/cdlgmdffilesetup.ui
  src/cdlgmdffilesetup.cpp 
  src/cdlgmdffilesetup.h

  src/cdlgmdffilemanual.ui
  src/cdlgmdffilemanual.cpp
  src/cdlgmdffilemanual.h

  src/cdlgmdffilefirmware.ui
  src/cdlgmdffilefirmware.cpp
  src/cdlgmdffilefirmware.h

  src/cdlgmdffiledriver.ui
  src/cdlgmdffiledriver.cpp
  src/cdlgmdffiledriver.h

  src/cdlgmdffile.ui
  src/cdlgmdffile.cpp
  src/cdlgmdffile.h

  src/cdlgmdfregister.ui
  src/cdlgmdfregister.cpp
  src/cdlgmdfregister.h

  src/cdlgmdfregisterlist.ui
  src/cdlgmdfregisterlist.cpp
  src/cdlgmdfregisterlist.h

  src/cdlgmdfbit.ui
  src/cdlgmdfbit.cpp
  src/cdlgmdfbit.h

  src/cdlgmdfbitlist.ui
  src/cdlgmdfbitlist.cpp
  src/cdlgmdfbitlist.h

  src/cdlgmdfvalue.ui
  src/cdlgmdfvalue.cpp
  src/cdlgmdfvalue.h

  src/cdlgmdfvaluelist.ui
  src/cdlgmdfvaluelist.cpp
  src/cdlgmdfvaluelist.h

  src/cdlgmdfremotevar.ui
  src/cdlgmdfremotevar.cpp
  src/cdlgmdfremotevar.h

  src/cdlgmdfremotevarlist.ui
  src/cdlgmdfremotevarlist.cpp
  src/cdlgmdfremotevarlist.h

  src/cdlgmdfdm.ui
  src/cdlgmdfdm.cpp
  src/cdlgmdfdm.h

  src/cdlgmdfdmaction.ui
  src/cdlgmdfdmaction.cpp
  src/cdlgmdfdmaction.h

  src/cdlgmdfdmactionparam.ui
  src/cdlgmdfdmactionparam.cpp
  src/cdlgmdfdmactionparam.h

  src/cdlgmdfevent.ui
  src/cdlgmdfevent.cpp
  src/cdlgmdfevent.h

  src/cdlgmdfeventdata.ui
  src/cdlgmdfeventdata.cpp
  src/cdlgmdfeventdata.h

  src/cdlgtxtsearch.ui
  src/cdlgtxtsearch.cpp
  src/cdlgtxtsearch.h

  src/cdlgselectmqtttopics.ui
  src/cdlgselectmqtttopics.cpp
  src/cdlgselectmqtttopics.h

  src/bootloaderwizard.h
  src/bootloaderwizard.cpp

  src/cdlgbootfirmware.ui
  src/cdlgbootfirmware.h
  src/cdlgbootfirmware.cpp

  src/cdlgselectbootalgorithm.ui
  src/cdlgselectbootalgorithm.h
  src/cdlgselectbootalgorithm.cpp

  src/cdlgselectinterface.cpp
  src/cdlgselectinterface.h
  src/cdlgselectinterface.ui

  ${vscp_SOURCE_DIR}/src/vscp/common/version.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscpremotetcpif.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscpremotetcpif.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscpdatetime.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscpdatetime.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/guid.h
  ${vscp_SOURCE_DIR}/src/vscp/common/guid.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-guid-parser.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-guid-parser.c
  ${vscp_SOURCE_DIR}/src/vscp/common/mdf.h
  ${vscp_SOURCE_DIR}/src/vscp/common/mdf.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscphelper.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscphelper.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscphelperlogging.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscphelperlogging.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscphelperlogging-forward.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/canal.h
  ${vscp_SOURCE_DIR}/src/vscp/common/canaldlldef.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscpcanaldeviceif.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscpcanaldeviceif.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/canal-xmlconfig.h
  ${vscp_SOURCE_DIR}/src/vscp/common/canal-xmlconfig.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/register.h
  ${vscp_SOURCE_DIR}/src/vscp/common/register.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-base.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-base.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-canal.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-canal.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-mqtt.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-mqtt.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-tcp.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-tcp.cpp
  ${SOCKETCAN_SOURCES}
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-ws1.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-ws1.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-ws2.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-ws2.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-websocket.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-websocket.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-udp.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-udp.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-multicast.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-multicast.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-level2.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-client-level2.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-bootdevice.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-bootdevice.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-bootdevice-pic1.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-bootdevice-pic1.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-bootdevice-vscp.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscp-bootdevice-vscp.cpp
  ${vscp_SOURCE_DIR}/src/vscp/common/vscpunit.h
  ${vscp_SOURCE_DIR}/src/vscp/common/vscpunit.cpp
  ${vscp_SOURCE_DIR}/src/common/vscphelper-common.cpp
  ${vscp_SOURCE_DIR}/src/common/vscpbase64.h
  ${vscp_SOURCE_DIR}/src/common/vscpbase64.c
  ${vscp_SOURCE_DIR}/src/common/vscp-aes.h
  ${vscp_SOURCE_DIR}/src/common/vscp-aes.c
  ${vscp_SOURCE_DIR}/src/common/crc.h
  ${vscp_SOURCE_DIR}/src/common/crc.c
  ${vscp_SOURCE_DIR}/src/common/crc8.h
  ${vscp_SOURCE_DIR}/src/common/crc8.c
  ${vscp_SOURCE_DIR}/src/common/vscpmd5.h
  ${vscp_SOURCE_DIR}/src/common/vscpmd5.c
  ${VSCP_MUSTACHE_INCLUDE_DIR}/mustache.hpp
  ${sqlite3_SOURCE_DIR}/sqlite3.h
  ${sqlite3_SOURCE_DIR}/sqlite3.c
  ${VSCP_BLE_SOURCES}
  install/${PROJECT_NAME}.desktop
  ${TS_FILES}   
) 

set_target_properties(${PROJECT_NAME} PROPERTIES
  WIN32_EXECUTABLE ON
  MACOSX_BUNDLE ON
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
  VSCP_HAVE_MADDY
  VSCP_ENABLE_HELPER_LOGGING
  VSCP_HELPER_LOGGING_EXPORTS
  VSCP_HELPER_LOGGING_BACKEND_EXPORTS
)

if(WIN32)
  enable_language(RC)
  target_sources(${PROJECT_NAME} PRIVATE src/vscpworks.rc)
elseif(APPLE)
  set(VSCP_MACOS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/icons/vscpworks.icns")
  target_sources(${PROJECT_NAME} PRIVATE "${VSCP_MACOS_ICON}")
  set_source_files_properties("${VSCP_MACOS_ICON}" PROPERTIES
    MACOSX_PACKAGE_LOCATION Resources
  )
  set_target_properties(${PROJECT_NAME} PROPERTIES
    MACOSX_BUNDLE_ICON_FILE vscpworks.icns
    # Qt's template plus the Bluetooth usage text macOS requires
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/MacOSXBundleInfo.plist.in"
  )
endif()

if(BUILD_TESTING)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_test(
    NAME source_syntax_smoke
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/test/source_syntax_smoke.py ${CMAKE_BINARY_DIR}/compile_commands.json
  )
  set_tests_properties(source_syntax_smoke PROPERTIES LABELS "smoke;compile" TIMEOUT 60)
  add_test(
    NAME update_build_version
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/test/update_build_version.py
  )
  set_tests_properties(update_build_version PROPERTIES LABELS "version" TIMEOUT 60)
  add_test(
    NAME find_mosquitto
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/test/find_mosquitto.py
  )
  set_tests_properties(find_mosquitto PROPERTIES LABELS "cmake" TIMEOUT 60)

  # Raw RS-232 window: terminal emulation (CR/LF, BS, TAB, ANSI, UTF-8, hex)
  add_executable(rs232_terminal_regressions
    test/rs232_terminal_regressions.cpp
    src/rs232terminal.cpp
  )
  target_link_libraries(rs232_terminal_regressions PRIVATE Qt6::Core)
  add_test(NAME rs232_terminal_regressions COMMAND rs232_terminal_regressions)
  set_tests_properties(rs232_terminal_regressions PROPERTIES TIMEOUT 30)

  # Raw RS-232 window: XMODEM receive (checksum, CRC, 1K, errors, timeouts)
  add_executable(rs232_xmodem_regressions
    test/rs232_xmodem_regressions.cpp
    src/rs232xmodem.cpp
  )
  target_link_libraries(rs232_xmodem_regressions PRIVATE Qt6::Core)
  add_test(NAME rs232_xmodem_regressions COMMAND rs232_xmodem_regressions)
  set_tests_properties(rs232_xmodem_regressions PROPERTIES TIMEOUT 30)

  # Raw RS-232 window: ZMODEM framing, receive and send (sender to receiver)
  add_executable(rs232_zmodem_regressions
    test/rs232_zmodem_regressions.cpp
    src/rs232zmodem.cpp
    src/rs232xmodem.cpp
  )
  target_link_libraries(rs232_zmodem_regressions PRIVATE Qt6::Core)
  add_test(NAME rs232_zmodem_regressions COMMAND rs232_zmodem_regressions)
  set_tests_properties(rs232_zmodem_regressions PROPERTIES TIMEOUT 60)

  # Raw RS-232 window: Kermit packets, receive and send (sender to receiver)
  add_executable(rs232_kermit_regressions
    test/rs232_kermit_regressions.cpp
    src/rs232kermit.cpp
    src/rs232xmodem.cpp
  )
  target_link_libraries(rs232_kermit_regressions PRIVATE Qt6::Core)
  add_test(NAME rs232_kermit_regressions COMMAND rs232_kermit_regressions)
  set_tests_properties(rs232_kermit_regressions PROPERTIES TIMEOUT 60)
  # Raw CAN window: CANAL drivers as Qt CAN bus devices, through a loopback
  # CANAL driver built with (fd) and without (std) the CAN FD functions
  foreach(_loopback fd std)
    add_library(canal_loopback_${_loopback} MODULE test/canal_loopback_driver.cpp)
    target_include_directories(canal_loopback_${_loopback} PRIVATE ${vscp_SOURCE_DIR}/src/vscp/common)
    set_target_properties(canal_loopback_${_loopback} PROPERTIES PREFIX "" AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    if(WIN32)
      target_sources(canal_loopback_${_loopback} PRIVATE test/canal_loopback_${_loopback}.def)
    endif()
  endforeach()
  target_compile_definitions(canal_loopback_fd PRIVATE LOOPBACK_FD)
  add_executable(rawcan_canal_regressions
    test/rawcan_canal_regressions.cpp
    src/canalcanbusdevice.h
    src/canalcanbusdevice.cpp
    src/rawcanconn.cpp
  )
  target_include_directories(rawcan_canal_regressions PRIVATE
    ${vscp_SOURCE_DIR}/src/vscp/common
    ${VSCP_NLOHMANN_INCLUDE_DIR}
  )
  target_compile_definitions(rawcan_canal_regressions PRIVATE
    LOOPBACK_FD_DRIVER="$<TARGET_FILE:canal_loopback_fd>"
    LOOPBACK_STD_DRIVER="$<TARGET_FILE:canal_loopback_std>"
  )
  add_dependencies(rawcan_canal_regressions canal_loopback_fd canal_loopback_std)
  target_link_libraries(rawcan_canal_regressions PRIVATE Qt6::Core Qt6::SerialBus)
  add_test(NAME rawcan_canal_regressions COMMAND rawcan_canal_regressions)
  set_tests_properties(rawcan_canal_regressions PROPERTIES TIMEOUT 60)

  if(NOT WIN32)
    add_executable(explorer_regressions
      test/explorer_regressions.cpp
      src/cfrmmqttexplorer.h
      src/cfrmrawcansession.h
      src/canalcanbusdevice.cpp
      src/rawcanconn.cpp
      src/explorerstyle.cpp
    )
    target_include_directories(explorer_regressions PRIVATE
      $<TARGET_PROPERTY:${PROJECT_NAME},INCLUDE_DIRECTORIES>
    )
    target_link_libraries(explorer_regressions PRIVATE
      Qt6::Widgets Qt6::SerialBus ${MOSQUITTO_LIBRARIES}
    )
    add_test(NAME explorer_regressions COMMAND explorer_regressions)

    # Bluetooth LE session window: decoding of E1, A2, F1 and L0 advertising
    # (vscp-ble vectors), without Bluetooth hardware
    add_executable(ble_session_regressions
      test/ble_session_regressions.cpp
      src/cfrmblesession.h
      src/explorerstyle.cpp
      ${VSCP_BLE_SOURCES}
    )
    target_compile_definitions(ble_session_regressions PRIVATE VSCPWORKS_BLE_TEST)
    target_include_directories(ble_session_regressions PRIVATE
      $<TARGET_PROPERTY:${PROJECT_NAME},INCLUDE_DIRECTORIES>
    )
    target_link_libraries(ble_session_regressions PRIVATE Qt6::Widgets Qt6::Bluetooth OpenSSL::Crypto)
    add_test(NAME ble_session_regressions COMMAND ble_session_regressions)
    set_tests_properties(ble_session_regressions PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30
    )
    set_tests_properties(explorer_regressions PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30
    )

    # Raw RS-232 window against a virtual serial port pair (needs Qt Test
    # and socat, skipped without socat)
    find_package(Qt6 QUIET COMPONENTS Test)
    if(TARGET Qt6::Test)
    add_executable(rs232_session_regressions
      test/rs232_session_regressions.cpp
      src/cfrmrs232session.h
      src/cdlgconnsettingsrs232.h
      src/cdlgconnsettingsrs232.cpp
      src/rs232terminal.cpp
      src/rs232xmodem.cpp
      src/rs232zmodem.cpp
      src/rs232kermit.cpp
      src/explorerstyle.cpp
    )
    target_include_directories(rs232_session_regressions PRIVATE
      $<TARGET_PROPERTY:${PROJECT_NAME},INCLUDE_DIRECTORIES>
    )
    target_link_libraries(rs232_session_regressions PRIVATE Qt6::Widgets Qt6::SerialPort Qt6::Test)
    add_test(NAME rs232_session_regressions COMMAND rs232_session_regressions)
    set_tests_properties(rs232_session_regressions PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 SKIP_RETURN_CODE 77
    )
    endif()
  endif()
endif()

if (MSVC)
  find_path(PTHREAD_INCLUDE_DIR pthread.h)
  find_path(MOSQUITTO_INCLUDE_DIR mosquitto.h)
  message(STATUS "Include: ${MOSQUITTO_INCLUDE_DIR}")

  include_directories( PUBLIC 
    ./src 
    ./build
    ./ui
    ${vscp_SOURCE_DIR}/src/vscp/common/
    ${vscp_SOURCE_DIR}/src/vscp/common/win32helpers
    ${vscp_SOURCE_DIR}/src/common
    ${vscp_SOURCE_DIR}/src/common/windows
    ${VSCP_NLOHMANN_INCLUDE_DIR}
    ${VSCP_SPDLOG_INCLUDE_DIR}
    ${VSCP_MUSTACHE_INCLUDE_DIR}
    ${VSCP_MADDY_INCLUDE_DIR}
    ${sqlite3_SOURCE_DIR}
    ${PThreads4W_INCLUDE_DIR}
    ${CMAKE_BINARY_DIR}
    ${OPENSSL_INCLUDE_DIR}
    ${MOSQUITTO_INCLUDE_DIR}
    ${EXPAT_INCLUDE_DIRS}
    ${DLFCN_INCLUDES}
    ${LOCAL_WIN_INCLUDE}
    ${LOCAL_SYSLOG_INCLUDE} 
    ${CURL_INCLUDE_DIR}
  )
else()
  include_directories( PUBLIC 
    ./src 
    ./build
    ./ui
    ${vscp_SOURCE_DIR}/src/vscp/common/
    ${vscp_SOURCE_DIR}/src/common
    ${VSCP_NLOHMANN_INCLUDE_DIR}
    ${VSCP_SPDLOG_INCLUDE_DIR}
    ${VSCP_MUSTACHE_INCLUDE_DIR}
    ${VSCP_MADDY_INCLUDE_DIR}
    ${sqlite3_SOURCE_DIR}
    ${CMAKE_BINARY_DIR}
    ${OPENSSL_INCLUDE_DIR}
    ${MOSQUITTO_INCLUDE_DIR}
    ${EXPAT_INCLUDE_DIRS}
    ${DLFCN_INCLUDES}
    ${LOCAL_WIN_INCLUDE}
    ${LOCAL_SYSLOG_INCLUDE} 
    ${CURL_INCLUDE_DIR}
  )
 endif()   

if (MSVC) 
  find_path(MOSQUITTO_LIB_DIR mosquitto.lib HINTS "${VCPKG_ROOT}/installed/x64-windows/lib")
  message(STATUS "Mosquitto lib: ${MOSQUITTO_LIB_DIR}  --- ${VCPKG_ROOT}/installed/x64-windows/lib/mosquitto.lib")
  link_directories(${MOSQUITTO_LIB_DIR})

target_link_libraries(${PROJECT_NAME} PRIVATE 
  ws2_32
  iphlpapi
  Qt6::Widgets
  Qt6::Qml
  Qt6::Charts
  Qt6::Help
  Qt6::SerialBus
  Qt6::SerialPort
  Qt6::Bluetooth
  PThreads4W::PThreads4W
  OpenSSL::SSL
  OpenSSL::Crypto
  OpenSSL::SSL 
  OpenSSL::Crypto
  ${MOSQUITTO_LIBRARIES}
  expat::expat
  CURL::libcurl
  dlfcn-win32::dl
)
# Load PThreads4W before VSCP's Windows semaphore header defines fallback macros.
target_compile_options(${PROJECT_NAME} PRIVATE
  "$<$<COMPILE_LANGUAGE:CXX>:/FI${PThreads4W_INCLUDE_DIR}/pthread.h>"
)
else()
target_link_libraries(${PROJECT_NAME} PRIVATE     
  Qt6::Widgets
  Qt6::Qml
  Qt6::Charts
  Qt6::Help
  Qt6::SerialBus
  Qt6::SerialPort
  Qt6::Bluetooth
  m
  dl
  Threads::Threads
  OpenSSL::SSL 
  OpenSSL::Crypto
  ${OPENSSL_LIBRARIES}
  ${MOSQUITTO_LIBRARIES}
  ${EXPAT_LIBRARIES}
  ${CURL_LIBRARIES}
  ${DLFCN_LIBS}
)
endif()

# vscp-ble headers
target_include_directories(${PROJECT_NAME} PRIVATE ${vscp_ble_SOURCE_DIR}/src)

# OS keyring for passwords and keys (QtKeychain)
target_link_libraries(${PROJECT_NAME} PRIVATE qt6keychain)
if(LIBSECRET_SUPPORT)
  target_compile_definitions(${PROJECT_NAME} PRIVATE VSCPWORKS_HAVE_LIBSECRET)
endif()

# UI designer: a web designer served on 127.0.0.1 (File -> UI designer).
# Needs Qt HttpServer; without it VSCP Works is built without the designer.
find_package(Qt6 ${REQUIRED_QT_VERSION} QUIET COMPONENTS HttpServer)
if(TARGET Qt6::HttpServer)
  message(STATUS "UI designer: on (Qt HttpServer found)")
  file(GLOB_RECURSE UIDESIGNER_WEB_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS
       ${CMAKE_CURRENT_SOURCE_DIR}/uidesigner/web/*)
  qt_add_resources(${PROJECT_NAME} "uidesigner" PREFIX "/" FILES ${UIDESIGNER_WEB_FILES})
  target_sources(${PROJECT_NAME} PRIVATE src/cuidesignerserver.cpp src/cuidesignerserver.h)
  target_link_libraries(${PROJECT_NAME} PRIVATE Qt6::HttpServer)
  target_compile_definitions(${PROJECT_NAME} PRIVATE VSCPWORKS_UIDESIGNER)
else()
  message(STATUS "UI designer: off (install the Qt HttpServer and Qt WebSockets modules to build it)")
endif()


if(MSVC)
  add_definitions(-D_CRT_SECURE_NO_WARNINGS)
  add_definitions(-DWIN32_LEAN_AND_MEANS)
  set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
  set(LIBS_SYSTEM ws2_32)
elseif(UNIX)
  set(LIBS_SYSTEM c stdc++)
endif()

#   ===========================  cpack  ===========================
if(EXISTS "${CMAKE_ROOT}/Modules/CPack.cmake")

include(InstallRequiredSystemLibraries)

file(READ "${CMAKE_SOURCE_DIR}/src/version.h" VSCP_VERSION_HEADER)
string(REGEX MATCH "#define VSCPWORKS_MAJOR_VERSION[ \t]+([0-9]+)" _ "${VSCP_VERSION_HEADER}")
set(CPACK_PACKAGE_VERSION_MAJOR "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define VSCPWORKS_MINOR_VERSION[ \t]+([0-9]+)" _ "${VSCP_VERSION_HEADER}")
set(CPACK_PACKAGE_VERSION_MINOR "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define VSCPWORKS_PATCH_VERSION[ \t]+([0-9]+)" _ "${VSCP_VERSION_HEADER}")
set(CPACK_PACKAGE_VERSION_PATCH "${CMAKE_MATCH_1}")
if(CPACK_PACKAGE_VERSION_MAJOR STREQUAL "" OR
   CPACK_PACKAGE_VERSION_MINOR STREQUAL "" OR
   CPACK_PACKAGE_VERSION_PATCH STREQUAL "")
  message(FATAL_ERROR "Unable to read the VSCP Works version from src/version.h")
endif()
set(CPACK_PACKAGE_VERSION "${CPACK_PACKAGE_VERSION_MAJOR}.${CPACK_PACKAGE_VERSION_MINOR}.${CPACK_PACKAGE_VERSION_PATCH}")

set(CPACK_GENERATOR "TGZ" CACHE STRING "CPack generator(s)")
if(WIN32)
  set(CPACK_IFW_ROOT "G:/Qt/QtIFW-4.8.1" CACHE PATH "Qt Installer Framework root")
else()
  set(CPACK_IFW_ROOT "$ENV{HOME}/Qt/QtIFW-4.8.1" CACHE PATH "Qt Installer Framework root")
endif()

if(UNIX AND NOT APPLE)
  find_program(LINUXDEPLOYQT_EXECUTABLE NAMES linuxdeployqt linuxdeployqt-continuous-x86_64.AppImage HINTS
    "$ENV{HOME}/.local/bin"
    "/usr/local/bin"
    "/usr/bin"
  )
  if(LINUXDEPLOYQT_EXECUTABLE)
    if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.2) # CPack AppImage generator
      set(CPACK_GENERATOR "TGZ;AppImage" CACHE STRING "CPack generator(s)" FORCE)
    else()
      set(CPACK_GENERATOR "TGZ" CACHE STRING "CPack generator(s)" FORCE)
    endif()
  endif()
endif()

find_program(BINARYCREATOR_EXECUTABLE NAMES binarycreator binarycreator.exe HINTS
  "${CPACK_IFW_ROOT}/bin"
  "$ENV{QTIFW_ROOT}/bin"
  "$ENV{QTDIR}/Tools/QtInstallerFramework/bin"
  "$ENV{QTDIR}/bin"
)

set(CPACK_USE_IFW OFF)
if(BINARYCREATOR_EXECUTABLE)
  set(CPACK_USE_IFW ON)
endif()

if(CPACK_USE_IFW)
  set(CPACK_GENERATOR "IFW" CACHE STRING "CPack generator(s)" FORCE)
elseif(UNIX AND NOT APPLE AND LINUXDEPLOYQT_EXECUTABLE)
  if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.2) # CPack AppImage generator
    set(CPACK_GENERATOR "TGZ;AppImage" CACHE STRING "CPack generator(s)" FORCE)
  else()
    set(CPACK_GENERATOR "TGZ" CACHE STRING "CPack generator(s)" FORCE)
  endif()
else()
  set(CPACK_GENERATOR "TGZ" CACHE STRING "CPack generator(s)" FORCE)
endif()

# Debian package (-DVSCPWORKS_PACKAGE_DEB=ON): installs to /usr and uses the
# distribution's Qt (needs Qt ${REQUIRED_QT_VERSION} or later, e.g. Debian 13
# trixie). The dependencies are found with dpkg-shlibdeps (package dpkg-dev).
option(VSCPWORKS_PACKAGE_DEB "Also make a Debian package (Linux, uses the distribution's Qt)" OFF)
if(VSCPWORKS_PACKAGE_DEB AND UNIX AND NOT APPLE)
  set(CPACK_GENERATOR "${CPACK_GENERATOR};DEB")
  set(CPACK_PACKAGING_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")
  set(CPACK_DEBIAN_PACKAGE_NAME "vscp-works-qt")
  set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
  set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Ake Hedman, the VSCP project <akhe@vscp.org>")
  set(CPACK_DEBIAN_PACKAGE_SECTION "net")
  set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/grodansparadis/vscp-works-qt")
  set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "VSCP Works, the VSCP toolbox")
  set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "VSCP Works, the VSCP toolbox
 Discover, configure and talk to VSCP devices over CANAL, TCP/IP, MQTT,
 SocketCAN, websockets, UDP, multicast, Bluetooth and serial connections:
 session windows, node scan, register and MDF based configuration,
 bootloading and more.")
  set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
  # Loaded at run time, so dpkg-shlibdeps can't see them: the X11/Wayland
  # platform plugins and the SQLite driver used by the help system
  set(CPACK_DEBIAN_PACKAGE_DEPENDS "qt6-qpa-plugins, libqt6sql6-sqlite")
  # QtKeychain loads libsecret at run time for GNOME Keyring and other
  # Secret Service keyrings
  set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, libsecret-1-0")
endif()

include(CPack)

if(UNIX AND NOT APPLE)
  add_custom_target(package-appimage
    COMMAND "${CMAKE_COMMAND}" -DPROJECT_NAME=${PROJECT_NAME} -DCMAKE_SOURCE_DIR=${CMAKE_SOURCE_DIR} -DCMAKE_BINARY_DIR=${CMAKE_BINARY_DIR} -DCPACK_PACKAGE_VERSION=${CPACK_PACKAGE_VERSION} -P "${CMAKE_SOURCE_DIR}/cmake/package_appimage.cmake"
    COMMENT "Creating AppImage package"
    VERBATIM
  )
endif()

if(CPACK_GENERATOR MATCHES "IFW")
  include(CPackIFW)

  set(CPACK_IFW_PACKAGE_NAME "vscp-works-qt")
  set(CPACK_IFW_PACKAGE_TITLE "VSCP Works Installer")
  set(CPACK_IFW_PACKAGE_PUBLISHER "Grodans Paradis AB")
  set(CPACK_IFW_PACKAGE_WIZARD_STYLE "Aero")
  set(CPACK_IFW_PACKAGE_WIZARD_SHOW_PAGE_LIST OFF)

  set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/install/licence.txt)

  if(WIN32)
    # Adds license info to package.xml file
    # Also copies licence.txt to 'meta' directory to display the license text in the installer.
    cpack_ifw_configure_component(${COMPONENT_NAME_MAIN} LICENSES "ICS License" ${CPACK_RESOURCE_FILE_LICENSE})

    # Customizing the UI with a script
    cpack_ifw_configure_component(${COMPONENT_NAME_MAIN} SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/../AwesomeWorld-Installer/installscript.qs)
    # ... and an associated .ui file
    cpack_ifw_configure_component(${COMPONENT_NAME_MAIN} USER_INTERFACES ${CMAKE_CURRENT_SOURCE_DIR}/../AwesomeWorld-Installer/page.ui)

    find_program(WINDEPLOYQT windeployqt HINTS "${_qt_bin_dir}")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/deploy-qt-windows.cmake.in" "${CMAKE_CURRENT_SOURCE_DIR}/deploy-qt-windows.cmake" @ONLY)

    # Adds basic repository entries to config.xml file
    # Runs repogen command on the packages directory
    cpack_ifw_add_repository("vscpworks" URL "https://vscp.org/downloads/vscpworks" )
  else()
    find_program(LINUXDEPLOYQT linuxdeployqt HINTS "${_qt_bin_dir}")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/deploy-qt-linux.cmake.in" "${CMAKE_CURRENT_SOURCE_DIR}/deploy-qt-linux.cmake" @ONLY)
    set(CPACK_PACKAGING_INSTALL_PREFIX "/opt")
  endif()
else()
  message(STATUS "Qt Installer Framework not found; using CPack generator '${CPACK_GENERATOR}'")
  set(CPACK_PACKAGING_INSTALL_PREFIX "")
endif()

endif() # "${CMAKE_ROOT}/Modules/CPack.cmake"

install(TARGETS ${PROJECT_NAME}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  BUNDLE DESTINATION .)

# Install the Qt runtime (libraries, plugins) with the program so the
# install tree and the archives made from it run without Qt installed.
# Uses windeployqt on Windows and macdeployqt on macOS. On by default on
# Windows and macOS. On Linux a system install uses the distribution's Qt,
# so it is off; turn it on for a TGZ that runs on its own (the AppImage
# bundles Qt itself with linuxdeploy).
if(WIN32 OR APPLE)
  set(_vscpworks_deploy_runtime_default ON)
else()
  set(_vscpworks_deploy_runtime_default OFF)
endif()
option(VSCPWORKS_DEPLOY_RUNTIME "Install the Qt runtime libraries and plugins with the program"
       ${_vscpworks_deploy_runtime_default})
if(VSCPWORKS_DEPLOY_RUNTIME)
  qt_generate_deploy_app_script(
    TARGET ${PROJECT_NAME}
    OUTPUT_SCRIPT _vscpworks_deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
  )
  install(SCRIPT ${_vscpworks_deploy_script})
endif()

if(UNIX AND NOT APPLE)
  # Desktop entry and the application icon in the hicolor theme, in all
  # sizes, so desktops like GNOME and KDE show it in menus, docks and the
  # window switcher
  install(FILES ${CMAKE_SOURCE_DIR}/install/${PROJECT_NAME}.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

  install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/icons/hicolor
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons
    FILES_MATCHING PATTERN "*.png")

  # Refresh the icon and desktop caches when installing directly. Packages
  # (DESTDIR set) leave this to the package manager.
  # (No return() here: in the generated install script it would end the
  # whole script and skip everything installed after this, e.g. in packages.)
  install(CODE "
    if(\"\$ENV{DESTDIR}\" STREQUAL \"\")
    set(_datadir \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}\")
    find_program(_gtk_update_icon_cache gtk-update-icon-cache)
    # Refresh an existing cache, which would otherwise hide the new icons.
    # Don't create one where there is none: a cache that later goes stale
    # hides the icons of programs installed after us.
    if(_gtk_update_icon_cache AND (EXISTS \"\${_datadir}/icons/hicolor/icon-theme.cache\" OR
                                   EXISTS \"\${_datadir}/icons/hicolor/index.theme\"))
      execute_process(COMMAND \${_gtk_update_icon_cache} -f -t \"\${_datadir}/icons/hicolor\"
                      OUTPUT_QUIET ERROR_QUIET)
    endif()
    find_program(_update_desktop_database update-desktop-database)
    if(_update_desktop_database)
      execute_process(COMMAND \${_update_desktop_database} \"\${_datadir}/applications\"
                      OUTPUT_QUIET ERROR_QUIET)
    endif()
    endif()
  ")
endif()

install(DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/icons/ DESTINATION ${CMAKE_INSTALL_DATADIR}/icons
  PATTERN "hicolor" EXCLUDE
  PATTERN "*.ico" EXCLUDE
  PATTERN "*.icns" EXCLUDE)

# Event database etc
install(DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/install/share/ DESTINATION ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME})

# Man page (man/vscp-works-qt.1.md, converted with pandoc)
include(ManPages)
vscp_add_man_pages(${PROJECT_SOURCE_DIR}/man)
