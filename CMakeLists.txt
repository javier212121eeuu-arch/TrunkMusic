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

# aml-psdk (se descarga solo)
set(PSDK_DIR "${CMAKE_SOURCE_DIR}/third_party/aml-psdk-repo")
if(NOT EXISTS "${PSDK_DIR}/aml-psdk")
  execute_process(COMMAND git clone --depth 1 https://github.com/AndroidModLoader/aml-psdk.git "${PSDK_DIR}")
endif()
file(GLOB_RECURSE PSDK_SRC "${PSDK_DIR}/aml-psdk/*.cpp")
list(FILTER PSDK_SRC EXCLUDE REGEX "TestBuild\\.cpp$")
target_sources(TrunkMusic PRIVATE ${PSDK_SRC})
target_include_directories(TrunkMusic PRIVATE "${PSDK_DIR}")

# Temporal: eventos, dibujo de rectangulos y texto del SDK
execute_process(COMMAND grep -nE "EVENT_SYM|DrawRect|PrintString|SetFontStyle|SetScale|SetColor|SetOrientation" "${PSDK_DIR}/aml-psdk/game_sa/Events.h" "${PSDK_DIR}/aml-psdk/game_sa/engine/Sprite2d.h" "${PSDK_DIR}/aml-psdk/game_sa/engine/Font.h"
  OUTPUT_VARIABLE PSDK_FIND)
message(STATUS "PSDK_FIND:\n${PSDK_FIND}")
