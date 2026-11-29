if(TARGET QmlTui::Core)
    set(_ex_core QmlTui::Core)
    set(_ex_controls QmlTui::Controls)
else()
    set(_ex_core qmltui::core)
    set(_ex_controls qmltui::controls)
endif()

if(TARGET QmlTui::Runner)
    set(_ex_runner QmlTui::Runner)
elseif(TARGET qmltui::runner)
    set(_ex_runner qmltui::runner)
else()
    set(_ex_runner "")
endif()

set(_hello_deps
    DEPENDENCIES
        TARGET QmlTuiCharts
)
get_target_property(_core_imported ${_ex_core} IMPORTED)
if(_core_imported)
    if(QmlTui_QML_IMPORT_PATH)
        list(APPEND _hello_deps IMPORT_PATH "${QmlTui_QML_IMPORT_PATH}")
    endif()
else()
    list(APPEND _hello_deps
        TARGET ${_ex_core}
        TARGET ${_ex_controls}
    )
endif()

qt_add_executable(charts_hello
    main.cpp
)

qt_add_qml_module(charts_hello
    URI ChartsHelloExample
    QML_FILES
        Main.qml
    ${_hello_deps}
)

target_link_libraries(charts_hello PRIVATE
    Qt6::Core
    Qt6::Qml
    ${_ex_core}
    ${_ex_controls}
    QmlTui::Charts
)
if(TARGET QmlTuiChartsplugin)
    add_dependencies(charts_hello QmlTuiChartsplugin)
endif()

if(QMLTUI_CHARTS_INSTALL AND NOT EMSCRIPTEN)
    _qmltui_charts_set_install_rpath(charts_hello "${CMAKE_INSTALL_BINDIR}")
    install(TARGETS charts_hello
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        COMPONENT examples
    )
endif()

if(QMLTUI_CHARTS_BUILD_TESTS AND _ex_runner)
    target_link_libraries(charts_hello PRIVATE ${_ex_runner})
    qmltui_add_scenario(
        NAME test_runner_charts_hello
        TARGET charts_hello
        SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/smoke.js"
        COLUMNS 96
        ROWS 28
        CLOCK VIRTUAL
    )
    if(QMLTUI_RECORD_DIR)
        qmltui_add_scenario(
            NAME charts_hello_demo
            TARGET charts_hello
            SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/demo.js"
            COLUMNS 96
            ROWS 28
            CLOCK VIRTUAL
            RECORD hello_charts.cast
            LABELS Demo
        )
    endif()
endif()
