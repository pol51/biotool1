cmake_minimum_required(VERSION 3.10.0)

project(biotool1)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if(APPLE OR WIN32)
  if(DEFINED ENV{QTDIR})
    set(CMAKE_PREFIX_PATH $ENV{QTDIR} ${CMAKE_PREFIX_PATH})
  else()
    message(FATAL_ERROR "ERROR: Environment variable QTDIR is not set. Please locate your Qt folder.")
  endif()
endif()

################################################################################
# Build
################################################################################
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CPM_DOWNLOAD_VERSION 0.38.2)
set(CPM_DOWNLOAD_LOCATION "${CMAKE_BINARY_DIR}/cmake/CPM.cmake")
if(NOT (EXISTS ${CPM_DOWNLOAD_LOCATION}))
  file(DOWNLOAD "https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_DOWNLOAD_VERSION}/CPM.cmake" ${CPM_DOWNLOAD_LOCATION})
endif()
include(${CPM_DOWNLOAD_LOCATION})

CPMAddPackage(
  NAME earcut
  GITHUB_REPOSITORY mapbox/earcut.hpp
  VERSION 2.2.4
  DOWNLOAD_ONLY YES
)

CPMAddPackage(
  NAME opencv
  GITHUB_REPOSITORY opencv/opencv
  GIT_TAG 4.10.0
  EXCLUDE_FROM_ALL YES
  OPTIONS
    "BUILD_WITH_STATIC_CRT OFF"
    "WITH_LAPACK OFF"
    "WITH_EIGEN OFF"
    "WITH_OPENMP OFF"
    "WITH_VA OFF"
    "WITH_VA_INTEL OFF"
    "WITH_OPENCL_SVM OFF"
    "BUILD_PACKAGE OFF"
    "BUILD_opencv_world OFF"
    "BUILD_SHARED_LIBS OFF"
    "BUILD_LIST core,imgproc"
    "BUILD_TESTS OFF"
    "BUILD_PERF_TESTS OFF"
    "BUILD_EXAMPLES OFF"
    "BUILD_DOCS OFF"
    "BUILD_opencv_apps OFF"
    "BUILD_opencv_python3 OFF"
    "BUILD_JAVA OFF"
    "BUILD_ZLIB ON"
    "WITH_IPP OFF"
    "WITH_ITT OFF"
    "WITH_OPENCL OFF"
    "WITH_CUDA OFF"
    "WITH_FFMPEG OFF"
    "WITH_GTK OFF"
    "WITH_QT OFF"
    "WITH_OPENGL OFF"
)

add_library(opencv_headers INTERFACE)
target_include_directories(opencv_headers INTERFACE
  ${opencv_SOURCE_DIR}/include
  ${opencv_SOURCE_DIR}/modules/core/include
  ${opencv_SOURCE_DIR}/modules/imgproc/include
  ${CMAKE_BINARY_DIR}
)
target_link_libraries(opencv_headers INTERFACE opencv_core opencv_imgproc)

add_library(earcut INTERFACE)
target_include_directories(earcut INTERFACE ${earcut_SOURCE_DIR}/include)

find_package(Qt6 COMPONENTS Core Gui Widgets OpenGL OpenGLWidgets Xml REQUIRED)
find_package(OpenGL REQUIRED)

file(GLOB_RECURSE SRCS src/*.cpp src/*.h src/*.ui)
include_directories(src)

file(GLOB_RECURSE IMAGES ${CMAKE_CURRENT_SOURCE_DIR}/res/*.png)
set(IMAGES_QRC res/icons.qrc)
file(WRITE ${IMAGES_QRC} "<RCC>\n    <qresource prefix=\"/icons\">\n")
foreach(image_file ${IMAGES})
  file(RELATIVE_PATH image_file_relative_path ${CMAKE_CURRENT_SOURCE_DIR}/res ${image_file})
  get_filename_component(image_file_short_name ${image_file} NAME_WE)
  file(APPEND ${IMAGES_QRC} "        <file alias=\"${image_file_short_name}\">${image_file_relative_path}</file>\n")
endforeach()
file(APPEND ${IMAGES_QRC} "    </qresource>\n</RCC>")

if(APPLE)
  set(EXECUTABLE_TYPE MACOSX_BUNDLE)
elseif(WIN32)
  set(EXECUTABLE_TYPE WIN32)
endif()

qt_add_executable(${PROJECT_NAME} MACOSX_BUNDLE WIN32 ${SRCS} ${IMAGES} ${IMAGES_QRC})
target_link_libraries(${PROJECT_NAME} PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets Qt6::Xml OpenGL::GL earcut opencv_core opencv_imgproc)
target_link_libraries(${PROJECT_NAME} PRIVATE opencv_headers)
if(WIN32)
  set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
if(APPLE)
  set_source_files_properties(${OSX_RESOURCES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(${PROJECT_NAME} PROPERTIES MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/res/Info.plist.in)
endif()
################################################################################


################################################################################
# Install
################################################################################
if(APPLE)
  install(TARGETS ${PROJECT_NAME} DESTINATION . COMPONENT Runtime)
endif()
if(WIN32)
  install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION . COMPONENT Runtime)

  foreach(lib Qt6::Core Qt6::Gui Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets Qt6::Xml)
    get_target_property(lib_location ${lib} LOCATION)
    if(lib_location)
      get_filename_component(lib_name "${lib_location}" NAME_WE)
      get_filename_component(lib_dir "${lib_location}" DIRECTORY)
      set(dll_name "${lib_name}.dll")
      set(dll_path "${lib_dir}/${dll_name}")
      if(EXISTS "${dll_path}")
        install(FILES "${dll_path}" DESTINATION . COMPONENT Runtime)
      endif()
    endif()
  endforeach()

  set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
  include(InstallRequiredSystemLibraries)

  get_target_property(qt_qmake_import Qt6::qmake IMPORTED_LOCATION)
  get_filename_component(qt_prefix "${qt_qmake_import}" DIRECTORY)
  get_filename_component(qt_prefix "${qt_prefix}" DIRECTORY)
  
  set(platforms_dir "${qt_prefix}/plugins/platforms")
  if(EXISTS "${platforms_dir}")
    install(FILES "${platforms_dir}/qwindows.dll" DESTINATION platforms COMPONENT Runtime)
  endif()

  set(imageformats_dir "${qt_prefix}/plugins/imageformats")
  if(EXISTS "${imageformats_dir}")
    install(FILES "${imageformats_dir}/qtiff.dll" DESTINATION imageformats COMPONENT Runtime)
    install(FILES "${imageformats_dir}/qjpeg.dll" DESTINATION imageformats COMPONENT Runtime)
  endif()
endif()
################################################################################


################################################################################
# Packaging
################################################################################
if(APPLE)
  set(PACKAGE_VERSION "1.0.0.0")

  set(CPACK_PACKAGE_FILE_NAME ${PROJECT_NAME})
  set(CPACK_PACKAGE_EXECUTABLES ${PROJECT_NAME} ${PROJECT_NAME})
  set(CPACK_PACKAGE_VENDOR ${APPVENDOR})
  set(CPACK_PACKAGE_VERSION ${PACKAGE_VERSION})
  set(CPACK_PACKAGE_VERSION_MAJOR ${PACKAGE_VERSION_MAJOR})
  set(CPACK_PACKAGE_VERSION_MINOR ${PACKAGE_VERSION_MINOR})
  set(CPACK_PACKAGE_VERSION_PATCH ${PACKAGE_VERSION_PATCH})
  set(CPACK_PACKAGE_VERSION_TWEAK ${PACKAGE_VERSION_TWEAK})

  set(CPACK_SOURCE_PACKAGE_FILE_NAME ${PACKAGE_NAME}-${PACKAGE_VERSION})

  set(MACOSX_BUNDLE_INFO_STRING           "${PROJECT_NAME} ${PACKAGE_VERSION}")
  set(MACOSX_BUNDLE_BUNDLE_VERSION        "${PROJECT_NAME} ${PACKAGE_VERSION}")
  set(MACOSX_BUNDLE_LONG_VERSION_STRING   "${PROJECT_NAME} ${PACKAGE_VERSION}")
  set(MACOSX_BUNDLE_SHORT_VERSION_STRING  "${PACKAGE_VERSION}")
  set(MACOSX_BUNDLE_BUNDLE_NAME           "${PROJECT_NAME}")

  set(CPACK_GENERATOR "DragNDrop")
  set(CPACK_DMG_FORMAT "UDBZ")
  set(CPACK_DMG_VOLUME_NAME "${PROJECT_NAME}")
  set(CPACK_SYSTEM_NAME "OSX")
  set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PACKAGE_VERSION}")

  set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${BIN_INSTALL_DIR}")
  include(InstallRequiredSystemLibraries)

  set(QT_DIR          ${Qt6_QTCORE_LIBRARY}/../..)
  set(FRAMEWORKS_DST  @executable_path/../Frameworks)
  
  get_target_property(uic_location Qt6::uic IMPORTED_LOCATION)
  get_filename_component( _dir ${uic_location} DIRECTORY)
  set(deployqt "${_dir}/macdeployqt")
  if(NOT EXISTS ${deployqt})
    message(FATAL_ERROR "Failed to locate deployqt executable: [${deployqt}]")
  endif()
  
  install(CODE "set(deployqt \"${deployqt}\")" COMPONENT Runtime)
  install(CODE [===[
    execute_process(COMMAND "${deployqt}" "${CMAKE_INSTALL_PREFIX}/biotool1.app" -executable="${CMAKE_INSTALL_PREFIX}/biotool1.app/Contents/MacOS/biotool1")
  ]===] COMPONENT Runtime)

  include(CPack)
endif()
if(WIN32)
  set(PACKAGE_VERSION "1.0.0.0")

  set(CPACK_PACKAGE_NAME ${PROJECT_NAME})
  set(CPACK_PACKAGE_VENDOR ${APPVENDOR})
  set(CPACK_PACKAGE_VERSION ${PACKAGE_VERSION})
  set(CPACK_PACKAGE_VERSION_MAJOR ${PACKAGE_VERSION_MAJOR})
  set(CPACK_PACKAGE_VERSION_MINOR ${PACKAGE_VERSION_MINOR})
  set(CPACK_PACKAGE_VERSION_PATCH ${PACKAGE_VERSION_PATCH})
  set(CPACK_PACKAGE_VERSION_TWEAK ${PACKAGE_VERSION_TWEAK})
  set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PACKAGE_VERSION}")

set(CPACK_GENERATOR "NSIS")
  set(CPACK_NSIS_DISPLAY_NAME ${PROJECT_NAME})
  set(CPACK_NSIS_PACKAGE_NAME ${PROJECT_NAME})
  set(CPACK_PACKAGE_INSTALL_DIRECTORY ${PROJECT_NAME})
  set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.txt")
  set(CPACK_MONOLITHIC_INSTALL TRUE)
  set(CPACK_PACKAGE_EXECUTABLES ${PROJECT_NAME} ${PROJECT_NAME})
  set(CPACK_NSIS_MENU_LINKS
    "${PROJECT_NAME}.exe" "${PROJECT_NAME}"
  )
  set(CPACK_NSIS_MUI_FINISHPAGE_RUN "")

  include(CPack)
endif()
###############################################################################
