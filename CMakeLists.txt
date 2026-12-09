cmake_minimum_required(VERSION 3.18)
project(TrunkMusic LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(AML_PSDK_DIR "${CMAKE_SOURCE_DIR}/include" CACHE PATH "Carpeta con mod/amlmod.h")

add_library(TrunkMusic SHARED main.cpp)
target_include_directories(TrunkMusic PRIVATE ${AML_PSDK_DIR})
set_target_properties(TrunkMusic PROPERTIES OUTPUT_NAME "TrunkMusic" PREFIX "lib")
target_link_libraries(TrunkMusic log)
