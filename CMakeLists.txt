# Top-level build: defines the tympanicz executable, its C++ sources, QML module and themes.
cmake_minimum_required(VERSION 3.21)
project(tympanicz VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(tympanicz
    src/app/main.cpp
    src/theme/ThemeEngine.h
    src/theme/ThemeEngine.cpp
)

qt_add_qml_module(tympanicz
    URI Tympanicz
    VERSION 1.0
    QML_FILES
        qml/Main.qml
    RESOURCES
        themes/default-dark.json
        themes/default-light.json
)

# A macOS .app bundle also avoids the "tympanicz" binary clashing with the "Tympanicz/" QML
# module dir on case-insensitive file systems.
set_target_properties(tympanicz PROPERTIES MACOSX_BUNDLE TRUE WIN32_EXECUTABLE TRUE)
target_include_directories(tympanicz PRIVATE src)
target_link_libraries(tympanicz PRIVATE Qt6::Quick Qt6::QuickControls2)

include(GNUInstallDirs)
install(TARGETS tympanicz BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX AND NOT APPLE AND NOT ANDROID)
    install(FILES packaging/linux/io.github.evelynnsrepos.tympanicz.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/linux/io.github.evelynnsrepos.tympanicz.metainfo.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    install(FILES packaging/linux/io.github.evelynnsrepos.tympanicz.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()
