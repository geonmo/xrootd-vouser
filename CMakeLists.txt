cmake_minimum_required(VERSION 3.16)
project(xrootd-vouser VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

include(GNUInstallDirs)

option(BUILD_TESTS "Build the unit tests" OFF)

find_package(Xrootd REQUIRED)

# XRootD resolves "libXrdFoo.so" to "libXrdFoo-<plugin version>.so".
if(NOT XROOTD_PLUGIN_VERSION)
  set(XROOTD_PLUGIN_VERSION ${XROOTD_VERSION_MAJOR})
endif()
if(XROOTD_VERSION VERSION_LESS "6.0.0")
  message(FATAL_ERROR "XRootD >= 6.0 required, found ${XROOTD_VERSION} in ${XROOTD_INCLUDES}. Set XROOTD_DIR.")
endif()
message(STATUS "XRootD ${XROOTD_VERSION}: ${XROOTD_INCLUDES}, ${XROOTD_UTILS_LIB}")

add_compile_options(-Wall -Wextra -Werror)

function(vouser_plugin target source symfile)
  add_library(${target} MODULE ${source})
  target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/src)
  # XRootD headers as SYSTEM: their own warnings must not fail our -Werror build
  target_include_directories(${target} SYSTEM PRIVATE ${XROOTD_INCLUDES} ${XROOTD_PRIVATE_INCLUDES})
  target_link_libraries(${target} PRIVATE ${XROOTD_UTILS_LIB})
  target_link_options(${target} PRIVATE
    -Wl,--no-undefined
    -Wl,--version-script=${PROJECT_SOURCE_DIR}/configs/${symfile})
  set_target_properties(${target} PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "${target}-${XROOTD_PLUGIN_VERSION}"
    SUFFIX ".so"
    LINK_DEPENDS ${PROJECT_SOURCE_DIR}/configs/${symfile})
  install(TARGETS ${target} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
endfunction()

vouser_plugin(XrdSecEntityVoUser src/XrdSecEntityVoUser.cc export-symbols-entity)
vouser_plugin(XrdHttpVoUser      src/XrdHttpVoUser.cc      export-symbols-http)

install(FILES README.md README.ko.md configs/xrootd-vouser.sample.cfg
  DESTINATION ${CMAKE_INSTALL_DOCDIR})

if(BUILD_TESTS)
  enable_testing()
  add_executable(VoUserTests tests/VoUserTests.cc)
  target_include_directories(VoUserTests PRIVATE ${PROJECT_SOURCE_DIR}/src)
  add_test(NAME VoUserTests COMMAND VoUserTests)
endif()
