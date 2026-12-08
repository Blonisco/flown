cmake_minimum_required(VERSION 3.19)
project(whu LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Sql Widgets Test)

include(CTest)

qt_standard_project_setup()

add_subdirectory(src/core)

qt_add_executable(flown
    WIN32 MACOSX_BUNDLE
    main.cpp
    src/gui/mainwindow.cpp
    src/gui/mainwindow.h
    src/gui/mainwindow.ui
)

target_link_libraries(flown
    PRIVATE
        flown_core
        Qt::Widgets
)

if(BUILD_TESTING)
    add_executable(flown_gui_test
        src/gui/test/test_mainwindow.cpp
        src/gui/mainwindow.cpp
        src/gui/mainwindow.h
        src/gui/mainwindow.ui
    )
    target_link_libraries(flown_gui_test PRIVATE flown_core Qt6::Widgets Qt6::Test)
    add_test(NAME flown_gui_test COMMAND flown_gui_test)
    set_tests_properties(flown_gui_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

install(TARGETS flown
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET flown
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
