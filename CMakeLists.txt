cmake_minimum_required(VERSION 3.19)
project(soundpadm LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Multimedia)



qt_standard_project_setup()
qt_add_executable(soundpadm
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui

    Zavdan.h
    Zastavka.h

    VirtualMic.h
    Backdrop.h
    GlobalHotkeys.h
)

target_link_libraries(soundpadm
    PRIVATE
        Qt::Core
        Qt6::Widgets
        Qt6::Multimedia
)

install(TARGETS soundpadm
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET soundpadm
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
