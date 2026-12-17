cmake_minimum_required(VERSION 3.21)
project(QuickCut VERSION 0.3.0 LANGUAGES CXX)
include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(WIN32)
  set(quickcut_dialog_module Widgets)
  set(quickcut_unused_picker portalfilepicker)
else()
  set(quickcut_dialog_module DBus)
  set(quickcut_unused_picker windowsfilepicker)
endif()
find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Multimedia Test
             ${quickcut_dialog_module})

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB omacut_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM omacut_sources
     "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/src/${quickcut_unused_picker}.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/src/${quickcut_unused_picker}.h")
add_library(omacut_core STATIC ${omacut_sources})
target_include_directories(omacut_core PUBLIC src)
target_link_libraries(omacut_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::${quickcut_dialog_module})
if(WIN32)
  # The theme reads the Windows accent palette from the registry.
  target_link_libraries(omacut_core PUBLIC advapi32)
endif()
if(MSVC)
  target_compile_options(omacut_core PUBLIC /utf-8)
  target_compile_definitions(omacut_core PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
else()
  target_compile_options(omacut_core PUBLIC -Wall -Wextra)
endif()

qt_add_executable(quickcut WIN32 src/main.cpp src/resources.qrc)
if(WIN32)
  enable_language(RC)
  target_sources(quickcut PRIVATE src/quickcut.rc)
  target_include_directories(quickcut PRIVATE src)
endif()
target_link_libraries(quickcut PRIVATE omacut_core)
install(TARGETS quickcut RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  install(FILES pkgbuild/quickcut.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
  install(FILES pkgbuild/quickcut.svg DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
endif()

# The tests read the QML they drive straight from src/, beside this file.
enable_testing()
add_executable(omacut_tests tests/omacut_tests.cpp)
target_link_libraries(omacut_tests PRIVATE omacut_core Qt6::Test)
# GCC on aarch64 notes that passing a std::pair changed ABI in GCC 10.1, which
# only matters when linking against objects built by GCC 9 or older.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_compile_options(omacut_tests PRIVATE -Wno-psabi)
endif()
add_test(NAME omacut_tests COMMAND omacut_tests)
set_tests_properties(omacut_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
