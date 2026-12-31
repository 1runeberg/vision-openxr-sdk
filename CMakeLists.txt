# Copyright 2026-27 Rune Berg
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.22)
project(vision_openxr_sdk LANGUAGES NONE)

set(VISION_OPENXR_BACKEND "metal" CACHE STRING "Metal or Vulkan runtime")
set_property(CACHE VISION_OPENXR_BACKEND PROPERTY STRINGS metal vulkan)

if(NOT VISION_OPENXR_BACKEND MATCHES "^(metal|vulkan)$")
    message(FATAL_ERROR "VISION_OPENXR_BACKEND must be metal or vulkan")
endif()

set(VISION_OPENXR_SDK_DIR "${CMAKE_CURRENT_LIST_DIR}/sdk/${VISION_OPENXR_BACKEND}/xros")
add_library(VisionOpenXR::Runtime SHARED IMPORTED GLOBAL)
set_target_properties(VisionOpenXR::Runtime PROPERTIES
    FRAMEWORK TRUE
    IMPORTED_LOCATION "${VISION_OPENXR_SDK_DIR}/VisionOpenXR.framework/VisionOpenXR"
    INTERFACE_INCLUDE_DIRECTORIES "${VISION_OPENXR_SDK_DIR}/VisionOpenXR.framework/Headers")

if(VISION_OPENXR_BACKEND STREQUAL "vulkan")
    set(VULKAN_HEADERS_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/third_party/vulkan_headers/include")

    if(NOT EXISTS "${VULKAN_HEADERS_INCLUDE}/vulkan/vulkan.h")
        message(FATAL_ERROR "Initialise Vulkan-Headers with git submodule update --init --recursive")
    endif()

    add_library(VisionOpenXR::MoltenVK SHARED IMPORTED GLOBAL)
    set_target_properties(VisionOpenXR::MoltenVK PROPERTIES
        FRAMEWORK TRUE
        IMPORTED_LOCATION "${VISION_OPENXR_SDK_DIR}/MoltenVK.framework/MoltenVK"
        INTERFACE_INCLUDE_DIRECTORIES "${VULKAN_HEADERS_INCLUDE}")
    target_link_libraries(VisionOpenXR::Runtime INTERFACE VisionOpenXR::MoltenVK)
endif()
