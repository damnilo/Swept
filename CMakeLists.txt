cmake_minimum_required(VERSION 3.16)
project(Swept C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(swp
    compiler/src/Swept.c
    compiler/src/Arena.c
    compiler/src/Diag.c
    compiler/src/Span.c
    compiler/src/Lexer.c
    compiler/src/Expressions.c
    compiler/src/Parser.c
    compiler/src/Statements.c
    compiler/src/Resolve.c
    compiler/src/Type.c
    compiler/src/Codegen.c
    compiler/src/Runtime.c
)

target_include_directories(swp PRIVATE compiler/include)
target_compile_definitions(swp PRIVATE "SWEPT_RUNTIME=\"${CMAKE_SOURCE_DIR}/runtime/swept.c\"")

if(MSVC)
    target_compile_options(swp PRIVATE /W4)
else()
    target_compile_options(swp PRIVATE -Wall -Wextra)
endif()
