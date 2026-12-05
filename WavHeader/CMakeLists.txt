find_package(Qt6 REQUIRED COMPONENTS Core)

qt_add_library(WavHeader STATIC
    wavheader.cpp
    wavheader.h
)

target_link_libraries(WavHeader PUBLIC Qt6::Core)
target_include_directories(WavHeader PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
