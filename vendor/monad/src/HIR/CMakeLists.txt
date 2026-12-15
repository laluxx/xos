cmake_minimum_required(VERSION 3.16)
project(monad_hir_graph LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(HIR_GRAPH_SOURCES
    src/hir_util.c
    src/hir_sha256.c
    src/hir_hash.c
    src/hir_schema.c
    src/hir_builder.c
    src/hir_seal.c
    src/hir_verify.c
    src/hir_diagnostic.c
    src/hir_qtt_import.c
    src/hir_render.c)

add_library(monad_hir_graph STATIC ${HIR_GRAPH_SOURCES})
target_include_directories(monad_hir_graph PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(monad_hir_graph PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

function(hir_strict target)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endfunction()
hir_strict(monad_hir_graph)

# Production Monad bridge. Keep it out of the trusted standalone kernel: callers
# opt in by pointing HIR_MONAD_ROOT at the source directory containing qtt/,
# reader.h, types.h and effects/.
set(HIR_MONAD_ROOT "" CACHE PATH "Monad source root for the native QTT bridge")
if(HIR_MONAD_ROOT)
    add_library(monad_hir_qtt_bridge STATIC integration/hir_qtt_native.c)
    target_include_directories(monad_hir_qtt_bridge PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${HIR_MONAD_ROOT})
    target_link_libraries(monad_hir_qtt_bridge PUBLIC monad_hir_graph)
    hir_strict(monad_hir_qtt_bridge)
endif()

include(CTest)
if(BUILD_TESTING)
    foreach(test_name kernel qtt_import render instance_schema)
        add_executable(hir_${test_name}_tests tests/test_hir_${test_name}.c)
        target_include_directories(hir_${test_name}_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(hir_${test_name}_tests PRIVATE monad_hir_graph)
        hir_strict(hir_${test_name}_tests)
        add_test(NAME hir_${test_name}_tests COMMAND hir_${test_name}_tests)
    endforeach()

    add_executable(hir_qtt_native_tests
        tests/test_hir_qtt_native.c
        integration/hir_qtt_native.c)
    target_include_directories(hir_qtt_native_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/qtt_mock
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(hir_qtt_native_tests PRIVATE monad_hir_graph)
    hir_strict(hir_qtt_native_tests)
    add_test(NAME hir_qtt_native_tests COMMAND hir_qtt_native_tests)
endif()
