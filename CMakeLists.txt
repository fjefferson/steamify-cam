cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake" NO_POLICY_SCOPE)

project(${_name} VERSION ${_version} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ENABLE_FRONTEND_API ON)
set(ENABLE_QT ON)
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF CACHE BOOL "" FORCE)

include(compilerconfig)
include(defaults)
include(helpers)

add_library(${CMAKE_PROJECT_NAME} MODULE)

find_package(libobs REQUIRED)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::libobs)

if(ENABLE_FRONTEND_API)
  find_package(obs-frontend-api REQUIRED)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::obs-frontend-api)
endif()

if(ENABLE_QT)
  find_package(Qt6 COMPONENTS Widgets Core Gui Network REQUIRED)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Qt6::Core Qt6::Widgets Qt6::Gui Qt6::Network)
  if(WIN32)
    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE winhttp)
  endif()
  set_target_properties(
    ${CMAKE_PROJECT_NAME}
    PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON
  )
endif()

# v0.3.0: ONNX Runtime + DirectML para IA local
# TODO: Instalar via vcpkg: vcpkg install onnxruntime[directml]:x64-windows
# find_package(ONNX REQUIRED)
# target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ONNX::onnxruntime)

# v0.3.0: OpenCV para pré/pós-processamento de imagem
# TODO: Instalar via vcpkg: vcpkg install opencv:x64-windows
# find_package(OpenCV REQUIRED COMPONENTS core imgproc)
# target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE opencv_core opencv_imgproc)

target_sources(
  ${CMAKE_PROJECT_NAME}
  PRIVATE
    src/plugin-main.cpp
    src/version.hpp
    src/net/http-request.hpp
    src/net/http-request.cpp
    src/presets/cam-presets.hpp
    src/presets/cam-presets.cpp
    src/ai/cam-ai-client.hpp
    src/ai/cam-ai-client.cpp
    # v0.3.0: TODO - Adicionar após instalar ONNX Runtime + OpenCV via vcpkg
    # src/ai/onnx-manager.hpp
    # src/ai/onnx-manager.cpp
    # src/ai/model-downloader.hpp
    # src/ai/model-downloader.cpp
    # src/ai/inference-cache.hpp
    # src/ai/inference-cache.cpp
    # src/ai/ai-initializer.hpp
    # src/ai/ai-initializer.cpp
    src/filters/cam-filter.hpp
    src/filters/cam-filter.cpp
    src/filters/cube-lut.hpp
    src/filters/cube-lut.cpp
    src/ui/cam-studio-dialog.hpp
    src/ui/cam-studio-dialog.cpp
)

target_include_directories(
  ${CMAKE_PROJECT_NAME}
  PRIVATE
    src
    src/net
    src/presets
    src/ai
    src/filters
    src/ui
)

if(MSVC)
    target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE /utf-8)
endif()

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME ${_name})
