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

# Temporal: como se registran los eventos, colores, rectangulos y tamano de pantalla
execute_process(COMMAND sh -c "head -n 45 ${PSDK_DIR}/aml-psdk/game_sa/Events.h; echo ----RECT; grep -rnE -A8 '^(struct|class) (CRect|CRGBA)' ${PSDK_DIR}/aml-psdk/game_sa/base | head -n 40; echo ----SCREEN; grep -rnE 'RsGlobal|ScreenX|ScreenY|maximumWidth|GetScreenWidth|SCREEN_WIDTH' ${PSDK_DIR}/aml-psdk/game_sa | head -n 12"
  OUTPUT_VARIABLE PSDK_FIND)
message(STATUS "PSDK_FIND:\n${PSDK_FIND}")
