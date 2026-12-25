# Host checks that module tests report the numbers they read.

# add_metrics_check(<module> <library> <source dir> <header> <class> testName:metric,... )
function(add_metrics_check module library dir header class)
    set(target test_metrics_${module})
    add_executable(${target} check_metrics.cpp)
    target_link_libraries(${target} PRIVATE ${library})
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_compile_definitions(${target} PRIVATE
        MODULE_HEADER="${dir}/${header}" MODULE_CLASS=${class} MODULE_NAME="${module}")
    add_test(NAME ${target} COMMAND ${target} ${ARGN})
    set_tests_properties(${target} PROPERTIES TIMEOUT 300)
endfunction()

include(modules.cmake)
