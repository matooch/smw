# The iOS app: the same sources as the Makefile, plus the touch controls, with SDL built in. Made by build.sh.
cmake_minimum_required(VERSION 3.20)
set(CMAKE_OSX_DEPLOYMENT_TARGET 15.0 CACHE STRING "")  # For SDL too.
project(SMW C OBJC)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(SDL EXCLUDE_FROM_ALL)

file(GLOB SOURCES ${ROOT}/smb1/*.c ${ROOT}/smbll/*.c ${ROOT}/src/*.c ${ROOT}/src/snes/*.c)
list(APPEND SOURCES ${ROOT}/third_party/gl_core/gl_core_3_1.c ${ROOT}/src/platform/touch/touch_controls.c)
set(RESOURCES ${ROOT}/smw_assets.dat ${ROOT}/smw.ini ${ROOT}/assets/coop_characters.dat ${CMAKE_BINARY_DIR}/Assets.xcassets)

add_executable(SMW MACOSX_BUNDLE ${SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/SMWSceneDelegate.m ${RESOURCES})
target_include_directories(SMW PRIVATE ${ROOT} ${ROOT}/src ${CMAKE_CURRENT_SOURCE_DIR}/SDL/include)
target_compile_definitions(SMW PRIVATE SYSTEM_VOLUME_MIXER_AVAILABLE=0)
target_compile_options(SMW PRIVATE -O2 -fno-strict-aliasing -Wno-everything -fobjc-arc)
target_link_libraries(SMW PRIVATE SDL2main SDL2-static)
set_target_properties(SMW PROPERTIES
  RESOURCE "${RESOURCES}"
  MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist
  XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER com.matooch.smw
  XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
  XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
  XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
  XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${SMW_TEAM}")
