cmake_minimum_required(VERSION 3.21...4.1)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" RCLONE_BROWSER_VERSION LIMIT_COUNT 1)
string(STRIP "${RCLONE_BROWSER_VERSION}" RCLONE_BROWSER_VERSION)
# a new version number reconfigures the build by itself
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)

project(rclone-explorer VERSION ${RCLONE_BROWSER_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Linux desktops are asked over D-Bus: notifications, keeping awake, the portal
set(RB_DBUS OFF)
if(UNIX AND NOT APPLE)
  set(RB_DBUS ON)
endif()

set(RB_QT_MAJOR "" CACHE STRING "Force Qt major version (5 or 6); empty = auto")
if(RB_QT_MAJOR)
  find_package(Qt${RB_QT_MAJOR} REQUIRED COMPONENTS Core Gui Widgets Network Svg)
  if(RB_DBUS)
    find_package(Qt${RB_QT_MAJOR} REQUIRED COMPONENTS DBus)
  endif()
  set(QT_VERSION_MAJOR ${RB_QT_MAJOR})
else()
  find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
  find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui Widgets Network Svg)
  if(RB_DBUS)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS DBus)
  endif()
endif()
if(WIN32 AND QT_VERSION_MAJOR LESS 6)
  message(FATAL_ERROR "Windows builds require Qt 6 (6.8 or newer recommended)")
endif()
if(QT_VERSION_MAJOR EQUAL 5 AND Qt5Core_VERSION VERSION_LESS 5.15)
  message(FATAL_ERROR "Qt 5.15 or newer is required (found ${Qt5Core_VERSION})")
endif()
qt_standard_project_setup()
message(STATUS "Building Rclone Explorer ${RCLONE_BROWSER_VERSION} with Qt ${QT_VERSION_MAJOR}")

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/build")

# Since Qt 6.12 its headers give the compiler hints with which clang -O3 (18, and
# Apple's 17) drops a needed null check: OpenLocally::copyName crashed. So no hints.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC)
  add_compile_options("-D__builtin_assume(x)=((void)0)")
endif()

enable_testing()

add_subdirectory(src)
