cmake_minimum_required(VERSION 3.20)
project(pz3_directx_demo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_executable(pz3_ddraw WIN32
  src/ddraw_demo.cpp
)
target_compile_definitions(pz3_ddraw PRIVATE UNICODE _UNICODE)
target_link_libraries(pz3_ddraw PRIVATE ddraw dxguid winmm gdi32 user32)

add_executable(pz3_d3d9 WIN32
  src/d3d9_demo.cpp
)
target_compile_definitions(pz3_d3d9 PRIVATE UNICODE _UNICODE)
target_link_libraries(pz3_d3d9 PRIVATE d3d9 winmm gdi32 user32)
