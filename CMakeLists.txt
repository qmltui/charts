cmake_minimum_required(VERSION 3.21)
project(QmlTuiCharts VERSION 0.6.0 LANGUAGES CXX)

if(NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 17)
endif()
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
option(QMLTUI_CHARTS_INSTALL "Generate install rules for QmlTui.Charts" ${_charts_is_top_level})
option(QMLTUI_USE_INSTALLED "Consume an installed QmlTui 0.6 package instead of FetchContent" OFF)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(QMLTUI_INSTALL_QMLDIR "${CMAKE_INSTALL_LIBDIR}/qml" CACHE STRING
    "Install location for QmlTui QML modules")
set(QMLTUI_CHARTS_INSTALL_DOCDIR "${CMAKE_INSTALL_DATADIR}/doc/QmlTuiCharts" CACHE STRING
    "Install location for QmlTui.Charts documentation and license notices")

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

if(WIN32 OR NOT QT6_IS_SHARED_LIBS_BUILD OR (DEFINED BUILD_SHARED_LIBS AND NOT BUILD_SHARED_LIBS))
    set(_charts_static_qml_module STATIC)
else()
    set(_charts_static_qml_module)
endif()

set(_charts_rpath_origin "")
if(APPLE)
    set(_charts_rpath_origin "@loader_path")
elseif(UNIX AND NOT EMSCRIPTEN)
    set(_charts_rpath_origin "$ORIGIN")
endif()

function(_qmltui_charts_set_install_rpath target install_dir)
    if(NOT _charts_rpath_origin OR CMAKE_SKIP_INSTALL_RPATH OR CMAKE_SKIP_RPATH)
        return()
    endif()
    if(IS_ABSOLUTE "${install_dir}")
        set(_full_install_dir "${install_dir}")
    else()
        set(_full_install_dir "${CMAKE_INSTALL_PREFIX}/${install_dir}")
    endif()
    set(_full_libdir "${CMAKE_INSTALL_FULL_LIBDIR}")
    cmake_path(NORMAL_PATH _full_install_dir)
    cmake_path(NORMAL_PATH _full_libdir)
    file(RELATIVE_PATH _rel_libdir "${_full_install_dir}" "${_full_libdir}")
    if(_rel_libdir STREQUAL "" OR _rel_libdir STREQUAL ".")
        set(_rpath "${_charts_rpath_origin}")
    else()
        string(REGEX REPLACE "/+$" "" _rel_libdir "${_rel_libdir}")
        set(_rpath "${_charts_rpath_origin};${_charts_rpath_origin}/${_rel_libdir}")
    endif()
    set_target_properties(${target} PROPERTIES INSTALL_RPATH "${_rpath}")
endfunction()

set(_charts_module_deps
    DEPENDENCIES
        QtQml
)
get_target_property(_qmltui_is_imported QmlTui::Core IMPORTED)
if(_qmltui_is_imported)
    list(APPEND _charts_module_deps
        QmlTui
        QmlTui.Controls
    )
    if(QmlTui_QML_IMPORT_PATH)
        list(APPEND _charts_module_deps IMPORT_PATH "${QmlTui_QML_IMPORT_PATH}")
    endif()
else()
    list(APPEND _charts_module_deps
        TARGET QmlTui::Core
        TARGET QmlTui::Controls
    )
endif()

set(_charts_public_headers
    src/ChartHelpers.h
    src/TimeSeriesModel.h
    src/ChartAxis.h
    src/ReferenceLine.h
    src/AbstractSeries.h
    src/LineSeries.h
    src/AreaSeries.h
    src/ScatterSeries.h
    src/BarSeries.h
    src/ChartView.h
    src/Heatmap.h
    src/Gauge.h
)

set(_charts_qml_files
    qml/BarChart.qml
    qml/ChartLegend.qml
)

qt_add_qml_module(QmlTuiCharts
    URI QmlTui.Charts
    ${_charts_static_qml_module}
    OUTPUT_TARGETS _charts_output_targets
    OUTPUT_DIRECTORY "${QT_QML_OUTPUT_DIRECTORY}/QmlTui/Charts"
    SOURCES
        ${_charts_public_headers}
        src/TimeSeriesModel.cpp
        src/ChartAxis.cpp
        src/ReferenceLine.cpp
        src/AbstractSeries.cpp
        src/LineSeries.cpp
        src/AreaSeries.cpp
        src/ScatterSeries.cpp
        src/BarSeries.cpp
        src/ChartView.cpp
        src/Heatmap.cpp
        src/Gauge.cpp
    QML_FILES
        ${_charts_qml_files}
    ${_charts_module_deps}
)

target_include_directories(QmlTuiCharts
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/QmlTui/Charts>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(QmlTuiCharts
    PUBLIC
        Qt6::Core
        Qt6::Qml
        QmlTui::Core
        QmlTui::Controls
)

get_target_property(_charts_library_type QmlTuiCharts TYPE)
if(_charts_library_type STREQUAL "STATIC_LIBRARY")
    target_link_libraries(QmlTuiCharts INTERFACE QmlTuiChartsplugin)
elseif(_charts_library_type STREQUAL "SHARED_LIBRARY")
    if(PROJECT_VERSION_MAJOR EQUAL 0)
        set(_charts_soversion "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
    else()
        set(_charts_soversion "${PROJECT_VERSION_MAJOR}")
    endif()
    set_target_properties(QmlTuiCharts PROPERTIES
        VERSION "${PROJECT_VERSION}"
        SOVERSION "${_charts_soversion}"
    )
    unset(_charts_soversion)
endif()

set_target_properties(QmlTuiCharts PROPERTIES EXPORT_NAME Charts)
set_target_properties(QmlTuiChartsplugin PROPERTIES EXPORT_NAME ChartsPlugin)
_qmltui_charts_set_install_rpath(QmlTuiCharts "${CMAKE_INSTALL_LIBDIR}")
_qmltui_charts_set_install_rpath(QmlTuiChartsplugin "${QMLTUI_INSTALL_QMLDIR}/QmlTui/Charts")

if(NOT TARGET QmlTui::Charts)
    add_library(QmlTui::Charts ALIAS QmlTuiCharts)
endif()

set(QmlTuiCharts_QML_IMPORT_PATH "${QT_QML_OUTPUT_DIRECTORY}")
set(QmlTuiCharts_DOC_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(QmlTuiCharts_LICENSE_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSES/BSD-3-Clause.txt"
)
if(NOT _charts_is_top_level)
    set(QmlTuiCharts_QML_IMPORT_PATH "${QmlTuiCharts_QML_IMPORT_PATH}" PARENT_SCOPE)
    set(QmlTuiCharts_DOC_DIR "${QmlTuiCharts_DOC_DIR}" PARENT_SCOPE)
    set(QmlTuiCharts_LICENSE_FILES "${QmlTuiCharts_LICENSE_FILES}" PARENT_SCOPE)
endif()

if(QMLTUI_CHARTS_INSTALL)
    install(TARGETS QmlTuiCharts
        EXPORT QmlTuiChartsTargets
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    )
    install(TARGETS QmlTuiChartsplugin
        EXPORT QmlTuiChartsTargets
        LIBRARY DESTINATION "${QMLTUI_INSTALL_QMLDIR}/QmlTui/Charts"
        RUNTIME DESTINATION "${QMLTUI_INSTALL_QMLDIR}/QmlTui/Charts"
        ARCHIVE DESTINATION "${QMLTUI_INSTALL_QMLDIR}/QmlTui/Charts"
    )
    if(_charts_output_targets)
        install(TARGETS ${_charts_output_targets}
            EXPORT QmlTuiChartsTargets
            LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
            ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
            OBJECTS DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        )
    endif()
    install(FILES
        "${QT_QML_OUTPUT_DIRECTORY}/QmlTui/Charts/qmldir"
        "${QT_QML_OUTPUT_DIRECTORY}/QmlTui/Charts/QmlTuiCharts.qmltypes"
        DESTINATION "${QMLTUI_INSTALL_QMLDIR}/QmlTui/Charts"
    )
    install(FILES ${_charts_qml_files}
        DESTINATION "${QMLTUI_INSTALL_QMLDIR}/QmlTui/Charts/qml"
    )
    install(FILES "${QT_QML_OUTPUT_DIRECTORY}/QmlTui/Charts/qml/qmldir"
        DESTINATION "${QMLTUI_INSTALL_QMLDIR}/QmlTui/Charts/qml"
        OPTIONAL
    )
    install(FILES ${_charts_public_headers}
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/QmlTui/Charts"
    )

    configure_package_config_file(
        cmake/QmlTuiChartsConfig.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/QmlTuiChartsConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/QmlTuiCharts"
        PATH_VARS QMLTUI_INSTALL_QMLDIR QMLTUI_CHARTS_INSTALL_DOCDIR
    )
    if(PROJECT_VERSION_MAJOR EQUAL 0)
        set(_charts_version_compat SameMinorVersion)
    else()
        set(_charts_version_compat SameMajorVersion)
    endif()
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/QmlTuiChartsConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY ${_charts_version_compat}
    )
    unset(_charts_version_compat)
    install(EXPORT QmlTuiChartsTargets
        FILE QmlTuiChartsTargets.cmake
        NAMESPACE QmlTui::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/QmlTuiCharts"
    )
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/QmlTuiChartsConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/QmlTuiChartsConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/QmlTuiCharts"
    )
    install(FILES
        LICENSE.md
        LICENSES/BSD-3-Clause.txt
        DESTINATION "${QMLTUI_CHARTS_INSTALL_DOCDIR}"
    )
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
    if(TARGET QmlTuiChartsplugin)
        add_dependencies(tst_charts QmlTuiChartsplugin)
    endif()
    add_test(NAME tst_charts COMMAND tst_charts)
    set(_charts_test_import_dirs "${QT_QML_OUTPUT_DIRECTORY}")
    if(QmlTui_QML_IMPORT_PATH)
        list(APPEND _charts_test_import_dirs "${QmlTui_QML_IMPORT_PATH}")
    endif()
    list(REMOVE_DUPLICATES _charts_test_import_dirs)
    if(WIN32)
        string(REPLACE ";" "\\;" _charts_test_import_path "${_charts_test_import_dirs}")
    else()
        string(JOIN ":" _charts_test_import_path ${_charts_test_import_dirs})
    endif()
    set_tests_properties(tst_charts PROPERTIES
        ENVIRONMENT "QML2_IMPORT_PATH=${_charts_test_import_path};QML_IMPORT_PATH=${_charts_test_import_path}"
        LABELS "Unit"
    )
endif()

if(QMLTUI_CHARTS_BUILD_EXAMPLES)
    add_subdirectory(examples/hello_charts)
endif()

if(_charts_is_top_level AND COMMAND qmltui_scenario_editor_support)
    qmltui_scenario_editor_support()
endif()
