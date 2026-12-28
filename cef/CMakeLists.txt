cmake_minimum_required(VERSION 3.22)
project(reborn_cef LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)

# CEF_ROOT = extracted CEF "Standard Distribution" (Windows x64)
set(USE_SANDBOX OFF)  # prototype only
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)
add_subdirectory("${CEF_LIBCEF_DLL_WRAPPER_PATH}" libcef_dll_wrapper)

add_executable(reborn-cef WIN32 main.cpp ../res/app.manifest)
SET_EXECUTABLE_TARGET_PROPERTIES(reborn-cef)
add_dependencies(reborn-cef libcef_dll_wrapper)
SET_CEF_TARGET_OUT_DIR()
ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")
target_link_libraries(reborn-cef libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})

COPY_FILES(reborn-cef "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES(reborn-cef "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
add_custom_command(TARGET reborn-cef POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/../ui" "${CEF_TARGET_OUT_DIR}/ui"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/../assets/graphics" "${CEF_TARGET_OUT_DIR}/ui/graphics")
