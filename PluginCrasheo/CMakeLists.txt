cmake_minimum_required(VERSION 3.18)
project(PluginCrasheo LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)

set(AML_SRC "")
foreach(f logger.cpp config.cpp)
  if(EXISTS "${AML_DIR}/mod/${f}")
    list(APPEND AML_SRC "${AML_DIR}/mod/${f}")
  endif()
endforeach()

add_library(PluginCrasheo SHARED main.cpp ${AML_SRC})
target_include_directories(PluginCrasheo PRIVATE ${AML_DIR})
target_link_libraries(PluginCrasheo log)
