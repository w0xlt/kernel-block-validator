cmake_minimum_required(VERSION 3.16)
project(kernel_validate LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(kernel_validate
    src/main.cpp
    src/kernel_validation.cpp    # reused file
)

# ---- libbitcoinkernel (imported static) ----
# Set these when configuring CMake, e.g.:
#   -DBITCOIN_KERNEL_LIB=/Users/you/Dev/bitcoin/build/lib/libbitcoinkernel.a
#   -DBITCOIN_KERNEL_INCLUDE_DIR=/Users/you/Dev/bitcoin/src
set(BITCOIN_KERNEL_LIB "" CACHE FILEPATH "Path to libbitcoinkernel.a")
set(BITCOIN_KERNEL_INCLUDE_DIR "" CACHE PATH "Path to dir containing kernel/bitcoinkernel.h")

if (NOT BITCOIN_KERNEL_LIB OR NOT EXISTS "${BITCOIN_KERNEL_LIB}")
  message(FATAL_ERROR "Set -DBITCOIN_KERNEL_LIB to your libbitcoinkernel.a")
endif()
if (NOT BITCOIN_KERNEL_INCLUDE_DIR OR NOT EXISTS "${BITCOIN_KERNEL_INCLUDE_DIR}")
  message(FATAL_ERROR "Set -DBITCOIN_KERNEL_INCLUDE_DIR to the directory that contains kernel/bitcoinkernel.h")
endif()

add_library(bitcoinkernel STATIC IMPORTED GLOBAL)
set_target_properties(bitcoinkernel PROPERTIES
    IMPORTED_LOCATION "${BITCOIN_KERNEL_LIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${BITCOIN_KERNEL_INCLUDE_DIR}"
)

# Threads are often needed by the kernel; safe to link them.
find_package(Threads REQUIRED)

target_link_libraries(kernel_validate PRIVATE bitcoinkernel Threads::Threads)
