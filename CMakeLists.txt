cmake_minimum_required(VERSION 3.18)
project(TrunkMusic LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(AML_PSDK_DIR "${CMAKE_SOURCE_DIR}/include" CACHE PATH "Carpeta con mod/amlmod.h")

# Fuentes de AML que implementan Logger y Config
set(AML_SRC "")
foreach(f logger.cpp config.cpp)
  if(EXISTS "${AML_PSDK_DIR}/mod/${f}")
    list(APPEND AML_SRC "${AML_PSDK_DIR}/mod/${f}")
  else()
    message(WARNING "No se encontro ${AML_PSDK_DIR}/mod/${f}")
  endif()
endforeach()

add_library(TrunkMusic SHARED main.cpp ${AML_SRC})
target_include_directories(TrunkMusic PRIVATE ${AML_PSDK_DIR})
set_target_properties(TrunkMusic PROPERTIES OUTPUT_NAME "TrunkMusic" PREFIX "lib")
target_link_libraries(TrunkMusic log)
