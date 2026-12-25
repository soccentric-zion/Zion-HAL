# Installs only the module list into a scratch prefix and compares it.
set(prefix "${BUILD_DIR}/module_registry_install_test")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}"
            --component module_registry --prefix "${prefix}"
    RESULT_VARIABLE status)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "cmake --install failed: ${status}")
endif()

set(installed "${prefix}/${DATADIR}/zion/modules.yaml")
if(NOT EXISTS "${installed}")
    message(FATAL_ERROR "not installed: ${installed}")
endif()
file(SHA256 "${installed}" got)
file(SHA256 "${SOURCE_FILE}" want)
if(NOT got STREQUAL want)
    message(FATAL_ERROR "installed file differs from ${SOURCE_FILE}")
endif()
