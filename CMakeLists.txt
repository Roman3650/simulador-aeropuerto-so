cmake_minimum_required(VERSION 3.16)

project(SimuladorAeropuerto LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)
include(CTest)

# Equivale a "src/*.cpp", pero CMake vuelve a configurar
# automaticamente cuando se agrega o quita un .cpp.
file(GLOB FUENTES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(aeropuerto ${FUENTES})

target_include_directories(aeropuerto PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(aeropuerto PRIVATE Threads::Threads)
if(MSVC)
    target_compile_options(aeropuerto PRIVATE /W4)
else()
    target_compile_options(aeropuerto PRIVATE -Wall -Wextra)
endif()

if(BUILD_TESTING)
    set(FUENTES_MODULOS ${FUENTES})
    list(REMOVE_ITEM FUENTES_MODULOS "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
    add_executable(aeropuerto_tests tests/test_simulador.cpp ${FUENTES_MODULOS})
    target_include_directories(aeropuerto_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(aeropuerto_tests PRIVATE Threads::Threads)
    if(MSVC)
        target_compile_options(aeropuerto_tests PRIVATE /W4)
    else()
        target_compile_options(aeropuerto_tests PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME aeropuerto_tests
             COMMAND aeropuerto_tests
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()
