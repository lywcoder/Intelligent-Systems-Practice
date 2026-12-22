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
function(lab_test name source)
    add_executable(${name} ${source})
    # Release 模式也保留原测试中的 assert 及断言内的操作。
    if(MSVC)
        target_compile_options(${name} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${name} PRIVATE -UNDEBUG)
    endif()
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endfunction()

add_executable(heap heap/main.cpp)
add_executable(traffic traffic/main.cpp)
foreach(lab IN ITEMS books dict)
    add_executable(${lab} ${lab}/main.cpp)
    if(BUILD_TESTING)
        lab_test(${lab}_test ${lab}/test.cpp)
        add_test(NAME ${lab}_console
            COMMAND ${CMAKE_COMMAND} -DLAB=${lab} "-DAPP=$<TARGET_FILE:${lab}>"
                    "-DOUTPUT=${PROJECT_BINARY_DIR}" -P ui/check_console.cmake
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    endif()
endforeach()

