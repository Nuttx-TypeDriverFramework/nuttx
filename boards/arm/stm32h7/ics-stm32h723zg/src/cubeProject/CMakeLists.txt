cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME cubemx)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

#增加全局编译选项 -fno-short-enums
add_compile_options(-fno-short-enums)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    Core/Src/qspi_w25q256.c
    Core/Src/disk_test.c
    Core/Src/ics_boot.c
    Core/Src/hal2nuttx.tim.c
    ReadFirmware/Firmware.InterFace.c
    ReadFirmware/Firmware.Port.c
    ReadFirmware/Jumper.cpp
    ReadFirmware/IDL/XrpcCodeGen/Cpp/FirmwareV12.EmbedXrpcSerialization.cpp
    EmbedLibrary/Win32.Port/El.Win32.Port.cpp
    EmbedLibrary/SoftCrc32.c
    mbedtls/library/bignum.c
    mbedtls/library/platform_util.c
    mbedtls/mbedtls.port.c
    mbedtls/library/aes.c
    mbedtls/library/rsa.c
    mbedtls/library/sha1.c
    mbedtls/library/sha256.c
    mbedtls/library/sha512.c
    mbedtls/library/md.c
    mbedtls/library/md5.c
    mbedtls/library/cmac.c
    mbedtls/library/cipher.c
    mbedtls/library/rsa_alt_helpers.c
    mbedtls/library/oid.c
    mbedtls/library/cipher_wrap.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
    ${CMAKE_SOURCE_DIR}/ReadFirmware
    ${CMAKE_SOURCE_DIR}/ReadFirmware/IDL/XrpcCodeGen/Cpp
    ${CMAKE_SOURCE_DIR}/EmbedLibrary
    ${CMAKE_SOURCE_DIR}/mbedtls/include
    ${CMAKE_SOURCE_DIR}/mbedtls
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

target_compile_definitions(FreeRTOS PRIVATE
    configAPPLICATION_ALLOCATED_HEAP=1
    configHEAP_5_REGIONS=xHeap_5_Regions
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
#elf生成bin s19文件
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.bin
    COMMAND ${CMAKE_OBJCOPY} -O srec $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.s19
    COMMENT "Generating binary and s19 files: ${CMAKE_PROJECT_NAME}.bin, ${CMAKE_PROJECT_NAME}.s19"
)