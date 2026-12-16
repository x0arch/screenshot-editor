cmake_minimum_required(VERSION 3.20)

project(screenshot-editor VERSION 0.1.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Concurrent)
find_package(ZLIB REQUIRED)

qt_add_executable(screenshot-editor
    src/main.cpp
    src/canvas.cpp
    src/colorpicker.cpp
    src/document.cpp
    src/editorwindow.cpp
    src/effects.cpp
    src/export.cpp
    src/selftest.cpp
    src/tools.cpp
)

target_link_libraries(screenshot-editor PRIVATE Qt6::Widgets Qt6::Concurrent ZLIB::ZLIB)

target_compile_options(screenshot-editor PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

install(TARGETS screenshot-editor RUNTIME DESTINATION bin)
install(FILES packaging/io.github.x0arch.ScreenshotEditor.desktop DESTINATION share/applications)
install(FILES resources/io.github.x0arch.ScreenshotEditor.svg DESTINATION share/icons/hicolor/scalable/apps)

# Use the linked libraries to derive the Ubuntu runtime dependencies.
set(CPACK_PACKAGE_CONTACT "x0arch <x0arch@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Annotate screenshots and copy the result to the clipboard")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libxcb-cursor0")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, wl-clipboard, xclip, qt6-image-formats-plugins")
install(FILES LICENSE DESTINATION share/doc/screenshot-editor RENAME copyright)
set(CPACK_RPM_PACKAGE_LICENSE "MIT")
set(CPACK_RPM_PACKAGE_RECOMMENDS "wl-clipboard, xclip, qt6-qtimageformats")
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION "/usr/share/applications" "/usr/share/icons" "/usr/share/icons/hicolor" "/usr/share/icons/hicolor/scalable" "/usr/share/icons/hicolor/scalable/apps")
include(CPack)
