if (NOT FTXUI_BUILD_TESTS)
  return()
endif()

enable_testing()

include(cmake/ftxui_find_google_test.cmake)

add_executable(ftxui-tests
  src/ftxui/component/animation_test.cpp
  src/ftxui/component/button_test.cpp
  src/ftxui/component/collapsible_test.cpp
  src/ftxui/component/component_test.cpp
  src/ftxui/component/container_test.cpp
  src/ftxui/component/dropdown_test.cpp
  src/ftxui/component/hoverable_test.cpp
  src/ftxui/component/input_test.cpp
  src/ftxui/component/menu_test.cpp
  src/ftxui/component/modal_test.cpp
  src/ftxui/component/radiobox_test.cpp
  src/ftxui/component/resizable_split_test.cpp
  src/ftxui/component/app_test.cpp
  src/ftxui/component/slider_test.cpp
  src/ftxui/component/task_test.cpp
  src/ftxui/component/terminal_input_parser_test.cpp
  src/ftxui/component/toggle_test.cpp
  src/ftxui/dom/blink_test.cpp
  src/ftxui/dom/bold_test.cpp
  src/ftxui/dom/border_test.cpp
  src/ftxui/dom/canvas_test.cpp
  src/ftxui/dom/color_test.cpp
  src/ftxui/dom/dbox_test.cpp
  src/ftxui/dom/dim_test.cpp
  src/ftxui/dom/flexbox_helper_test.cpp
  src/ftxui/dom/flexbox_test.cpp
  src/ftxui/dom/gauge_test.cpp
  src/ftxui/dom/gridbox_test.cpp
  src/ftxui/dom/hbox_test.cpp
  src/ftxui/dom/hyperlink_test.cpp
  src/ftxui/dom/italic_test.cpp
  src/ftxui/dom/linear_gradient_test.cpp
  src/ftxui/dom/scroll_indicator_test.cpp
  src/ftxui/dom/selection_test.cpp
  src/ftxui/dom/separator_test.cpp
  src/ftxui/dom/spinner_test.cpp
  src/ftxui/dom/table_test.cpp
  src/ftxui/dom/text_test.cpp
  src/ftxui/dom/underlined_test.cpp
  src/ftxui/dom/vbox_test.cpp
  src/ftxui/screen/color_test.cpp
  src/ftxui/screen/compatibility_test.cpp
  src/ftxui/screen/string_test.cpp
  src/ftxui/util/ref_test.cpp
)

target_link_libraries(ftxui-tests
  PRIVATE component
  PRIVATE GTest::gtest
  PRIVATE GTest::gtest_main
)
target_include_directories(ftxui-tests
  PRIVATE src
)
target_compile_features(ftxui-tests PRIVATE cxx_std_20)

# Disable unity build for tests. There are several files defining the same
# function in different anonymous namespaces. This is not allowed in unity
# builds, as it would result in multiple definitions of the same function.
set_target_properties(ftxui-tests PROPERTIES UNITY_BUILD OFF)

if (FTXUI_MICROSOFT_TERMINAL_FALLBACK)
  target_compile_definitions(ftxui-tests
    PRIVATE "FTXUI_MICROSOFT_TERMINAL_FALLBACK")
endif()

include(GoogleTest)
gtest_discover_tests(ftxui-tests
  DISCOVERY_TIMEOUT 600
)

add_executable(ftxui_ui_test
  src/ftxui/ui/state_test.cpp
  src/ftxui/ui/theme_test.cpp
  src/ftxui/ui/keymap_test.cpp
  src/ftxui/ui/router_test.cpp
  src/ftxui/ui/logpanel_test.cpp
  src/ftxui/ui/datatable_test.cpp
  src/ftxui/ui/form_test.cpp
  src/ftxui/ui/textinput_test.cpp
  src/ftxui/ui/grid_test.cpp
  src/ftxui/ui/dialog_test.cpp
  src/ftxui/ui/binding_test.cpp
  src/ftxui/ui/lcars_test.cpp
  src/ftxui/ui/alert_test.cpp
  src/ftxui/ui/animation_test.cpp
  src/ftxui/ui/devtools_test.cpp
  src/ftxui/ui/registry_test.cpp
  src/ftxui/ui/typewriter_test.cpp
  src/ftxui/ui/rich_text_test.cpp
  src/ftxui/ui/json_test.cpp
  src/ftxui/ui/constraint_layout_test.cpp
  src/ftxui/ui/sql_test.cpp
  src/ftxui/ui/physics_test.cpp
  src/ftxui/ui/hot_reload_test.cpp
  src/ftxui/ui/time_travel_test.cpp
  src/ftxui/ui/spatial_test.cpp
)

# These ui modules use POSIX sockets, dlopen, popen or process APIs with no
# Windows implementation yet (or depend on one that does): their tests are built on
# Linux and macOS only. The rest of ui, and all of screen, dom and component,
# builds everywhere. Porting them is tracked separately; the README's platform
# table lists them.
if(NOT WIN32)
  target_sources(ftxui_ui_test PRIVATE
    src/ftxui/ui/collab_test.cpp
    src/ftxui/ui/live_source_test.cpp
    src/ftxui/ui/distributed_test.cpp
    src/ftxui/ui/wasm_test.cpp
    src/ftxui/ui/llm_test.cpp
    src/ftxui/ui/webgl_test.cpp
    src/ftxui/ui/web_bridge_test.cpp
    src/ftxui/ui/nl_theme_test.cpp
    src/ftxui/ui/video_test.cpp
    src/ftxui/ui/voice_test.cpp
    src/ftxui/ui/voice_theme_test.cpp
    src/ftxui/ui/plugin_test.cpp
    src/ftxui/ui/multiplayer_test.cpp
    src/ftxui/ui/codegen_test.cpp
    src/ftxui/ui/galaxy_test.cpp
  )
endif()

target_link_libraries(ftxui_ui_test
  PRIVATE ui
  PRIVATE GTest::gtest
  PRIVATE GTest::gtest_main
)

target_include_directories(ftxui_ui_test
  PRIVATE src
)

target_compile_features(ftxui_ui_test PRIVATE cxx_std_20)
set_target_properties(ftxui_ui_test PROPERTIES UNITY_BUILD OFF)

if (FTXUI_MICROSOFT_TERMINAL_FALLBACK)
  target_compile_definitions(ftxui_ui_test
    PRIVATE "FTXUI_MICROSOFT_TERMINAL_FALLBACK")
endif()

gtest_discover_tests(ftxui_ui_test
  DISCOVERY_TIMEOUT 600
)

#set(CMAKE_CTEST_ARGUMENTS "--rerun-failed --output-on-failure")
#set_tests_properties(gen_init_queries PROPERTIES FIXTURES_SETUP f_init_queries)
#set_tests_properties(test PROPERTIES  FIXTURES_REQUIRED f_init_queries)

# The single header (dist/ftxui.hpp), compiled as it is shipped: one
# translation unit with the implementation and one with declarations only,
# and nothing linked but the standard library and threads. The first check
# fails if a source changed and tools/amalgamate.py was not run again.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME SingleHeader.UpToDate
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/amalgamate.py --check
  )
endif()

find_package(Threads REQUIRED)
add_executable(ftxui_single_header_test
  dist/test_amalgamate.cpp
  dist/test_amalgamate_other.cpp
)
target_compile_features(ftxui_single_header_test PRIVATE cxx_std_20)
target_link_libraries(ftxui_single_header_test PRIVATE Threads::Threads)
set_target_properties(ftxui_single_header_test PROPERTIES
  UNITY_BUILD OFF
  CXX_EXTENSIONS OFF
)
if(MSVC)
  target_compile_options(ftxui_single_header_test PRIVATE /bigobj /utf-8)
endif()
add_test(NAME SingleHeader.CompilesLinksAndRuns
  COMMAND ftxui_single_header_test
)
