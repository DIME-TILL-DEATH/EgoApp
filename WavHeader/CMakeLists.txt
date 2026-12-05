find_package(Qt6 REQUIRED COMPONENTS Core)

add_library(WavHeader STATIC wavheader.cpp wavheader.h)
add_library(WavHeader::WavHeader ALIAS WavHeader)
target_link_libraries(WavHeader PUBLIC Qt6::Core)
target_include_directories(WavHeader PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
set_target_properties(WavHeader PROPERTIES POSITION_INDEPENDENT_CODE ON)
