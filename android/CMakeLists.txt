cmake_minimum_required(VERSION 3.20)
project(OfflineTidesAndroid LANGUAGES CXX)
if(NOT ANDROID OR NOT ANDROID_ABI STREQUAL "arm64-v8a")
  message(FATAL_ERROR "This target requires the Android NDK and arm64-v8a")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(ORIGINAL ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(ENGINE ${ORIGINAL}/third_party/environmental-grib-generator)
set(SUPPORT "" CACHE PATH "Extracted OpenCPN Android support directory")
set(DEPS "" CACHE PATH "ARM64 static dependencies with include and lib")
set(CORE "" CACHE FILEPATH "OpenCPN Android libgorp.so")
set(QT ${SUPPORT}/qt5/build_arm64_O3/qtbase)
set(src ${CMAKE_CURRENT_BINARY_DIR}/src)
file(GLOB inputs CONFIGURE_DEPENDS "${ORIGINAL}/src/*.cpp" "${ORIGINAL}/src/*.h")
foreach(input IN LISTS inputs)
  get_filename_component(name "${input}" NAME)
  configure_file("${input}" "${src}/${name}" COPYONLY)
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS wxqt.patch)
execute_process(COMMAND patch --batch --fuzz=0 -p1 -i ${CMAKE_CURRENT_SOURCE_DIR}/wxqt.patch
                WORKING_DIRECTORY "${src}" COMMAND_ERROR_IS_FATAL ANY)
add_library(offlinetides_pi SHARED
  ${src}/xtidal_pi.cpp ${src}/xtidal_dialog.cpp ${src}/native_tide_host.cpp
  ${src}/forecast_export.cpp ${src}/native_tide_comparison.cpp
  ${src}/time_zone_support.cpp ${src}/xtidal_prediction.cpp
  ${ENGINE}/src/geo.cpp ${ENGINE}/src/model.cpp
  ${ENGINE}/src/random_access.cpp ${ENGINE}/src/tpxo.cpp
  ${ENGINE}/src/xtd.cpp ${ENGINE}/src/xtd_package.cpp)
target_include_directories(offlinetides_pi PRIVATE
  ${src} ${CMAKE_CURRENT_SOURCE_DIR} ${ENGINE}/include ${DEPS}/include
  ${ORIGINAL}/third_party/opencpn-libs/api-21
  ${SUPPORT}/wxWidgets/include
  ${SUPPORT}/wxWidgets/libs/arm64/lib/wx/include/arm-linux-androideabi-qt-unicode-static-3.1
  ${QT}/include ${QT}/include/QtCore ${QT}/include/QtGui
  ${QT}/include/QtWidgets ${QT}/include/QtOpenGL)
target_compile_definitions(offlinetides_pi PRIVATE
  __OCPN__ANDROID__ ANDROID __WXQT__ _FILE_OFFSET_BITS=64
  _LIBCPP_ENABLE_CXX20_REMOVED_TYPE_TRAITS
  ENVIRONMENTAL_XTD_RUNTIME_ONLY=1
  OFFLINETIDES_ANDROID_PLUGIN=1)
target_compile_options(offlinetides_pi PRIVATE -O2 -fvisibility=hidden
  -Wno-unused-command-line-argument -Wno-deprecated-declarations)
target_link_options(offlinetides_pi PRIVATE
  -Wl,--no-undefined -Wl,--exclude-libs,ALL -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384)
target_link_libraries(offlinetides_pi PRIVATE
  ${CORE}
  ${DEPS}/lib/libjsoncpp.a ${DEPS}/lib/libsodium.a ${DEPS}/lib/libzstd.a
  ${QT}/lib/libQt5Widgets.so ${QT}/lib/libQt5Gui.so
  ${QT}/lib/libQt5Core.so ${QT}/lib/libQt5OpenGL.so
  log android dl)
target_compile_options(offlinetides_pi PRIVATE -ffile-prefix-map=${CMAKE_BINARY_DIR}=.
  -ffile-prefix-map=${CMAKE_SOURCE_DIR}=android -ffile-prefix-map=${SUPPORT}=support)
target_link_options(offlinetides_pi PRIVATE -Wl,--strip-all)
