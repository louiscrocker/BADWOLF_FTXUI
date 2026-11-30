option(FTXUI_BUILD_APPS "Build the applications and games (ftop, ftgit, ftdb, ftsnake, ftmerge, ftlife, ftspace, ftchess, ftrogue)" OFF)
if(NOT FTXUI_BUILD_APPS)
  return()
endif()

function(ftxui_app name)
  add_executable(${name} ${name}/main.cpp)
  target_link_libraries(${name} PRIVATE ftxui::ui ftxui::component ftxui::dom ftxui::screen)
  target_include_directories(${name} PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
  )
  target_compile_features(${name} PRIVATE cxx_std_20)
  if(MSVC)
    target_compile_options(${name} PRIVATE /utf-8)
  endif()
  set_target_properties(${name} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/apps"
  )
endfunction()

ftxui_app(ftop)
if(WIN32)
  # NtQuerySystemInformation, for per-core CPU times.
  target_link_libraries(ftop PRIVATE ntdll)
endif()

# The games: one file each, on every platform. examples/games/ builds the
# same sources for the browser.
ftxui_app(ftsnake)
ftxui_app(ftmerge)
ftxui_app(ftlife)
ftxui_app(ftspace)
ftxui_app(ftchess)
ftxui_app(ftrogue)

# ftgit uses ui::ProcessPanel, one of the POSIX-only ui modules.
if(NOT WIN32)
  ftxui_app(ftgit)
endif()

# ftdb needs sqlite3
find_package(SQLite3 QUIET)
if(SQLite3_FOUND)
  ftxui_app(ftdb)
  target_link_libraries(ftdb PRIVATE SQLite::SQLite3)
  message(STATUS "ftdb: SQLite3 found — building database browser")
else()
  # Try to find sqlite3 manually (e.g. Homebrew on macOS)
  find_library(SQLITE3_LIB sqlite3 HINTS /opt/homebrew/lib /usr/local/lib /usr/lib)
  find_path(SQLITE3_INCLUDE sqlite3.h HINTS /opt/homebrew/include /usr/local/include /usr/include)
  if(SQLITE3_LIB AND SQLITE3_INCLUDE)
    ftxui_app(ftdb)
    target_include_directories(ftdb PRIVATE ${SQLITE3_INCLUDE})
    target_link_libraries(ftdb PRIVATE ${SQLITE3_LIB})
    message(STATUS "ftdb: SQLite3 found manually (${SQLITE3_LIB}) — building database browser")
  else()
    message(STATUS "ftdb: SQLite3 not found — skipping database browser")
  endif()
endif()
