cmake_minimum_required(VERSION 3.12)
project(student_ews C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(student_ews
    src/main.c
    src/analysis.c
    src/storage.c
    src/ui.c
)

if(MSVC)
    target_compile_options(student_ews PRIVATE /W4)
else()
    target_compile_options(student_ews PRIVATE -Wall -Wextra -Wpedantic -O2)
    target_link_libraries(student_ews PRIVATE m)
endif()
