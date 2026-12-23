cmake_minimum_required(VERSION 3.16)
project(DataStructureLab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8 /W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include(CTest)

# 两个固定样例的 main.cpp 保留供单独编译，四个项目目标都进入交互菜单。
add_executable(heap heap/console.cpp)
add_executable(traffic traffic/main.cpp)
add_executable(books books/main.cpp)
add_executable(dict dict/console.cpp)
if(BUILD_TESTING)
    # 回放四个终端菜单，核对实际操作后的数据和树形。
    foreach(lab IN ITEMS heap traffic books dict)
        add_test(NAME ${lab}_console
            COMMAND ${CMAKE_COMMAND} -DLAB=${lab} "-DAPP=$<TARGET_FILE:${lab}>"
                    "-DOUTPUT=${PROJECT_BINARY_DIR}" -P ui/check_console.cmake
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    endforeach()
endif()

