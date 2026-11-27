cmake_minimum_required(VERSION 3.21)
project(QmlTuiCharts VERSION 0.6.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_charts_is_top_level ON)
else()
    set(_charts_is_top_level OFF)
endif()

set(_charts_default_tests ${_charts_is_top_level})
if(EMSCRIPTEN)
    set(_charts_default_tests OFF)
endif()

option(QMLTUI_CHARTS_BUILD_TESTS "Build QmlTui.Charts unit and scenario tests" ${_charts_default_tests})
option(QMLTUI_CHARTS_BUILD_EXAMPLES "Build QmlTui.Charts example apps" ${_charts_is_top_level})
option(QMLTUI_USE_INSTALLED "Consume an installed QmlTui 0.6 package instead of FetchContent" OFF)

if(_charts_is_top_level)
    if(QMLTUI_CHARTS_BUILD_TESTS)
        include(CTest)
    endif()
    if(NOT TARGET QmlTui::Core)
        if(QMLTUI_USE_INSTALLED)
            find_package(Qt6 6.8 REQUIRED COMPONENTS Core Qml)
            qt_standard_project_setup(REQUIRES 6.8)
            find_package(QmlTui 0.6 REQUIRED COMPONENTS Core Controls OPTIONAL_COMPONENTS Runner)
        else()
            include(FetchContent)
            set(QMLTUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
            set(QMLTUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
            set(QMLTUI_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
            FetchContent_Declare(
                qmltui
                GIT_REPOSITORY https://github.com/qmltui/qmltui.git
                GIT_TAG main
                GIT_SHALLOW TRUE
            )
            FetchContent_MakeAvailable(qmltui)
            find_package(Qt6 6.8 REQUIRED COMPONENTS Core Qml)
            qt_standard_project_setup(REQUIRES 6.8)
        endif()
    endif()
    if(QMLTUI_CHARTS_BUILD_TESTS)
        find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    endif()
    set(QMLTUI_RECORD_DIR "${PROJECT_SOURCE_DIR}/docs/assets/casts")
    file(MAKE_DIRECTORY "${QMLTUI_RECORD_DIR}")
    find_program(QMLTUI_AGG_EXECUTABLE NAMES agg HINTS "$ENV{HOME}/.cargo/bin")
    if(QMLTUI_AGG_EXECUTABLE)
        set(QMLTUI_RECORD_POST_COMMAND
            "${QMLTUI_AGG_EXECUTABLE}"
            --theme asciinema
            --text-font-family "JetBrains Mono,Fira Code,SF Mono,Menlo,Consolas,Adwaita Mono,JetBrainsMono Nerd Font,Noto Sans Symbols 2,DejaVu Sans Mono,Liberation Mono"
            --quiet
            "<CAST>"
            "<CAST_STEM>.gif"
        )
    endif()
endif()

if(NOT QT_QML_OUTPUT_DIRECTORY)
    set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml" CACHE PATH
        "Build-tree location for generated QML modules")
endif()

set(_charts_module_deps
    DEPENDENCIES
        QtQml
)
get_target_property(_qmltui_is_imported QmlTui::Core IMPORTED)
if(_qmltui_is_imported)
    if(QmlTui_QML_IMPORT_PATH)
        list(APPEND _charts_module_deps IMPORT_PATH "${QmlTui_QML_IMPORT_PATH}")
    endif()
else()
    list(APPEND _charts_module_deps
        TARGET QmlTui::Core
        TARGET QmlTui::Controls
    )
endif()

qt_add_qml_module(QmlTuiCharts
    URI QmlTui.Charts
    STATIC
    OUTPUT_DIRECTORY "${QT_QML_OUTPUT_DIRECTORY}/QmlTui/Charts"
    SOURCES
        src/ChartHelpers.h
        src/TimeSeriesModel.h
        src/TimeSeriesModel.cpp
        src/ChartAxis.h
        src/ChartAxis.cpp
        src/ReferenceLine.h
        src/ReferenceLine.cpp
        src/AbstractSeries.h
        src/AbstractSeries.cpp
        src/LineSeries.h
        src/LineSeries.cpp
        src/AreaSeries.h
        src/AreaSeries.cpp
        src/ScatterSeries.h
        src/ScatterSeries.cpp
        src/BarSeries.h
        src/BarSeries.cpp
        src/ChartView.h
        src/ChartView.cpp
        src/Heatmap.h
        src/Heatmap.cpp
        src/Gauge.h
        src/Gauge.cpp
    QML_FILES
        qml/BarChart.qml
        qml/ChartLegend.qml
    ${_charts_module_deps}
)

target_include_directories(QmlTuiCharts
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(QmlTuiCharts
    PUBLIC
        Qt6::Core
        Qt6::Qml
        QmlTui::Core
        QmlTui::Controls
    INTERFACE
        QmlTuiChartsplugin
)

if(NOT TARGET QmlTui::Charts)
    add_library(QmlTui::Charts ALIAS QmlTuiCharts)
endif()

if(QMLTUI_CHARTS_BUILD_TESTS)
    qt_add_executable(tst_charts
        tests/tst_charts.cpp
    )
    target_link_libraries(tst_charts PRIVATE
        Qt6::Core
        Qt6::Qml
        Qt6::Test
        QmlTui::Core
        QmlTui::Controls
        QmlTui::Charts
    )
    add_test(NAME tst_charts COMMAND tst_charts)
    set_tests_properties(tst_charts PROPERTIES
        ENVIRONMENT "QML2_IMPORT_PATH=${QT_QML_OUTPUT_DIRECTORY};QML_IMPORT_PATH=${QT_QML_OUTPUT_DIRECTORY}"
        LABELS "Unit"
    )
endif()

if(QMLTUI_CHARTS_BUILD_EXAMPLES)
    add_subdirectory(examples/hello_charts)
endif()

if(_charts_is_top_level AND COMMAND qmltui_scenario_editor_support)
    qmltui_scenario_editor_support()
endif()
