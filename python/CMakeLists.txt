cmake_minimum_required(VERSION 3.15)
project(pyftxui CXX)

# NO_EXTRAS: no link-time optimisation of the module. The ftxui libraries it
# links are ordinary static libraries, and with GCC 15 an LTO module dropped
# an inline destructor (ftxui::InputOption) that their objects still called:
# "undefined reference to ftxui::InputOption::~InputOption()".
pybind11_add_module(_ftxui NO_EXTRAS src/bindings.cpp)

target_link_libraries(_ftxui PRIVATE ui component dom screen)

target_include_directories(_ftxui PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

set_target_properties(_ftxui PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    # Place the .so next to the Python package so `import _ftxui` works
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/pyftxui
)
