# The games in apps/, built for the browser so that the website can run them.
# A native build gets them from apps/ instead (-DFTXUI_BUILD_APPS=ON).
if(NOT EMSCRIPTEN)
  return()
endif()

function(game name)
  add_executable(ftxui_example_${name} ${PROJECT_SOURCE_DIR}/apps/${name}/main.cpp)
  target_link_libraries(ftxui_example_${name} PUBLIC component)
  set_property(GLOBAL APPEND PROPERTY FTXUI::EXAMPLES games/${name})
  target_compile_features(ftxui_example_${name} PRIVATE cxx_std_20)
endfunction(game)

game(ftsnake)
game(ftmerge)
game(ftlife)
game(ftspace)
game(ftchess)
game(ftrogue)
