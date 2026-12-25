# Host checks for the Zynq UltraScale+ port of the module tests.

add_executable(test_zynq_sysmon sysmon.cpp)
target_link_libraries(test_zynq_sysmon PRIVATE lib_base)
target_include_directories(test_zynq_sysmon PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME test_zynq_sysmon COMMAND test_zynq_sysmon)

# add_zynq_check(<module> <library> <source dir> <header> <class> [tests that skip off-board...])
function(add_zynq_check module library dir header class)
    set(target test_zynq_${module})
    add_executable(${target} check_module.cpp)
    target_link_libraries(${target} PRIVATE ${library})
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_compile_definitions(${target} PRIVATE
        MODULE_HEADER="${dir}/${header}" MODULE_CLASS=${class})
    add_test(NAME ${target} COMMAND ${target} ${CMAKE_SOURCE_DIR}/src/${dir} ${ARGN})
    set_tests_properties(${target} PROPERTIES TIMEOUT 300)
endfunction()

include(modules.cmake)

add_executable(test_zynq_required_parts required_parts.cpp)
target_link_libraries(test_zynq_required_parts PRIVATE software_interface_lib functional_safety_lib)
target_include_directories(test_zynq_required_parts PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME test_zynq_required_parts COMMAND test_zynq_required_parts)
