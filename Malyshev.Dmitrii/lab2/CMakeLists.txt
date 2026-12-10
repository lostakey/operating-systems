cmake_minimum_required(VERSION 3.16)
project(wolf_goats CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_compile_options(-Wall -Werror)

# Исполняемые файлы кладём в корень проекта: ./host_mmap, ./host_shm, ./host_pipe
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR})

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
find_package(Threads REQUIRED)
find_library(RT_LIBRARY rt)

# Все *.cpp подхватываются автоматически (CONFIGURE_DEPENDS - и при добавлении новых
# файлов без правки CMakeLists):
#   conn_<код>.cpp          - вид взаимодействия, для каждого создаются host_<код> (и client_<код>)
#   host.cpp / client.cpp   - функции main хоста и клиента
#   всё остальное           - общая часть, компилируется один раз в объектные файлы
file(GLOB ALL_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)

set(CONN_SOURCES ${ALL_SOURCES})
list(FILTER CONN_SOURCES INCLUDE REGEX ".*/conn_[^/]*\\.cpp$")

set(COMMON_SOURCES ${ALL_SOURCES})
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*/(conn_[^/]*|host|client)\\.cpp$")

add_library(common OBJECT ${COMMON_SOURCES})
target_include_directories(common PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(common PUBLIC Qt${QT_VERSION_MAJOR}::Widgets Threads::Threads)

foreach(CONN_SRC ${CONN_SOURCES})
    get_filename_component(CONN_NAME ${CONN_SRC} NAME_WE)
    string(REGEX REPLACE "^conn_" "" TYPE_CODE ${CONN_NAME})

    add_executable(host_${TYPE_CODE} ${CMAKE_SOURCE_DIR}/src/host.cpp ${CONN_SRC})
    target_link_libraries(host_${TYPE_CODE} PRIVATE common)

    # Независимая конфигурация: если есть client.cpp, собирается и client_<код>
    if(EXISTS ${CMAKE_SOURCE_DIR}/src/client.cpp)
        add_executable(client_${TYPE_CODE} ${CMAKE_SOURCE_DIR}/src/client.cpp ${CONN_SRC})
        target_link_libraries(client_${TYPE_CODE} PRIVATE common)
    endif()

    if(RT_LIBRARY)
        target_link_libraries(host_${TYPE_CODE} PRIVATE ${RT_LIBRARY})
    endif()
endforeach()
