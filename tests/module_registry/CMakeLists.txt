# Checks that the module list in protos/registry can be read.
# yaml-cpp is only needed for this test, so the HAL still builds without it.
find_package(yaml-cpp QUIET)
if(NOT yaml-cpp_FOUND)
    message(WARNING "yaml-cpp not found: test_module_registry is not built")
    return()
endif()

add_executable(test_module_registry main.cpp)
if(TARGET yaml-cpp::yaml-cpp)
    target_link_libraries(test_module_registry PRIVATE yaml-cpp::yaml-cpp)
else()
    target_link_libraries(test_module_registry PRIVATE yaml-cpp)
endif()
target_compile_definitions(test_module_registry PRIVATE
    HAL_PROTOS_DIR="${CMAKE_SOURCE_DIR}/protos")
add_test(NAME test_module_registry COMMAND test_module_registry)
