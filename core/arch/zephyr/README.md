# Building 4diac FORTE for Zephyr OS

The easiest integration into a Zephyr application can be achieved by adding 4diac FORTE to the app's West / CMake
build process as an external project. This has the important benefit that you don't have to discover and set all
the compiler paths, includes, and flags by yourself.

4diac FORTE requires Zephyr OS version 4.5 or later and **Zephyr SDK 1.0.1** or later (for C++20 support).

## Integrating 4diac FORTE into a Zephyr app

Your app's `CMakeLists.txt` should be based on this:

```cmake
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 4.5)

# Standard Zephyr package initialization
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(forte_zephyr_app LANGUAGES C CXX)

target_sources(app PRIVATE src/main.cpp)

include(ExternalProject)

set(FORTE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/org.eclipse.4diac.forte")
set(FORTE_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/forte-build")
set(FORTE_MAIN_LIB "${FORTE_BINARY_DIR}/libforte.a")
set(FORTE_LD_FILE "${CMAKE_CURRENT_BINARY_DIR}/forte_libs.ld")
set(FORTE_COLLECT_SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/collect_forte_libs.cmake")

# Auto-detect ccache if available on PATH
find_program(CCACHE_PROGRAM ccache)
set(FORTE_CCACHE_CACHE_ENTRIES "")
if(CCACHE_PROGRAM)
    message(STATUS "Auto-detected ccache for forte_external: ${CCACHE_PROGRAM}")
    set(FORTE_CCACHE_CACHE_ENTRIES "
set(CMAKE_C_COMPILER_LAUNCHER [==[${CCACHE_PROGRAM}]==] CACHE FILEPATH \"\" FORCE)
set(CMAKE_CXX_COMPILER_LAUNCHER [==[${CCACHE_PROGRAM}]==] CACHE FILEPATH \"\" FORCE)
")
endif()

# 1. Extract Zephyr's flags (this strips single-arg $<TARGET_PROPERTY:prop> expressions)
zephyr_get_include_directories_for_lang_as_string(C ZEPHYR_C_INCLUDES)
zephyr_get_include_directories_for_lang_as_string(CXX ZEPHYR_CXX_INCLUDES)

zephyr_get_compile_definitions_for_lang_as_string(C ZEPHYR_C_DEFINES)
zephyr_get_compile_definitions_for_lang_as_string(CXX ZEPHYR_CXX_DEFINES)

zephyr_get_compile_options_for_lang_as_string(C ZEPHYR_C_OPTIONS)
zephyr_get_compile_options_for_lang_as_string(CXX ZEPHYR_CXX_OPTIONS)

set(RAW_C_FLAGS "${CMAKE_C_FLAGS} ${ZEPHYR_C_OPTIONS} ${ZEPHYR_C_DEFINES} ${ZEPHYR_C_INCLUDES}")
set(RAW_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${ZEPHYR_CXX_OPTIONS} ${ZEPHYR_CXX_DEFINES} ${ZEPHYR_CXX_INCLUDES}")

# 2. Use file(GENERATE) to evaluate the remaining $<JOIN:...> and $<TARGET_PROPERTY:compiler,...> expressions
set(FORTE_CACHE_FILE "${CMAKE_CURRENT_BINARY_DIR}/forte_initial_cache.cmake")

file(GENERATE OUTPUT "${FORTE_CACHE_FILE}" CONTENT "
set(CMAKE_SYSTEM_NAME Generic CACHE STRING \"\" FORCE)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY CACHE STRING \"\" FORCE)
set(CMAKE_C_COMPILER [==[${CMAKE_C_COMPILER}]==] CACHE FILEPATH \"\" FORCE)
set(CMAKE_CXX_COMPILER [==[${CMAKE_CXX_COMPILER}]==] CACHE FILEPATH \"\" FORCE)
${FORTE_CCACHE_CACHE_ENTRIES}
set(CMAKE_AR [==[${CMAKE_AR}]==] CACHE FILEPATH \"\" FORCE)
set(CMAKE_RANLIB [==[${CMAKE_RANLIB}]==] CACHE FILEPATH \"\" FORCE)
set(CMAKE_C_FLAGS [==[${RAW_C_FLAGS}]==] CACHE STRING \"\" FORCE)
set(CMAKE_CXX_FLAGS [==[${RAW_CXX_FLAGS}]==] CACHE STRING \"\" FORCE)

# Required by 4diac FORTE for static library linking
set(CMAKE_LINK_LIBRARY_USING_WHOLE_ARCHIVE \"LINKER:--whole-archive\" \"<LINK_ITEM>\" \"LINKER:--no-whole-archive\" CACHE STRING \"\" FORCE)
set(CMAKE_LINK_LIBRARY_USING_WHOLE_ARCHIVE_SUPPORTED TRUE CACHE BOOL \"\" FORCE)
set(CMAKE_LINK_LIBRARY_WHOLE_ARCHIVE_ATTRIBUTES LIBRARY_TYPE=STATIC DEDUPLICATION=YES OVERRIDE=DEFAULT CACHE STRING \"\" FORCE)
")

# 3. Generate a build-time helper script that globs all compiled *.a files
#    and writes a GNU linker script fragment (forte_libs.ld)
file(WRITE "${FORTE_COLLECT_SCRIPT}" "
file(GLOB_RECURSE ALL_FORTE_ARCHIVES \"${FORTE_BINARY_DIR}/*.a\")
list(FILTER ALL_FORTE_ARCHIVES EXCLUDE REGEX \"CMakeFiles/\")
set(LD_CONTENT \"INPUT(\\n\")
foreach(archive IN LISTS ALL_FORTE_ARCHIVES)
    string(APPEND LD_CONTENT \"  \\\"\${archive}\\\"\\n\")
endforeach()
string(APPEND LD_CONTENT \")\\n\")
file(WRITE \"${FORTE_LD_FILE}\" \"\${LD_CONTENT}\")
file(TOUCH \"${FORTE_LD_FILE}\")
")

# Optional overrides for the generated IEC 61499 I/O FB type (.fbt)
set(FORTE_ZEPHYR_FBT_OUTPUT_DIR "" CACHE PATH "Optional output directory for generated ZephyrIO .fbt")
set(FORTE_ZEPHYR_IO_FB_NAME "" CACHE STRING "Optional override for generated IEC 61499 I/O FB type name")

# 4. Build FORTE and collect all generated .a archives right after compilation
ExternalProject_Add(forte_external
    DEPENDS zephyr_generated_headers
    SOURCE_DIR "${FORTE_SOURCE_DIR}"
    BINARY_DIR "${FORTE_BINARY_DIR}"
    BUILD_ALWAYS 1
    CMAKE_ARGS
        -G "Ninja"
        -C "${FORTE_CACHE_FILE}"
        # FORTE Zephyr Architecture & Library Settings
        -DFORTE_ARCHITECTURE=Zephyr
        -DFORTE_BUILD_EXECUTABLE=OFF
        -DFORTE_TESTS=OFF
        -DFORTE_LOGLEVEL=LOGWARNING
        -DFORTE_SUPPORT_BOOT_FILE=ON
        -DFORTE_BOOT_FILE_LOCATION=/lfs1/forte.fboot
        -DFORTE_COM_ETH=ON
        # Function Block Modules
        -DFORTE_MODULE_CONVERT=OFF
        -DFORTE_MODULE_IEC61131=ON
        -DFORTE_MODULE_ZEPHYR=ON
        -DFORTE_ZEPHYR_BASE=${ZEPHYR_BASE}
        -DFORTE_ZEPHYR_EDT_PICKLE=${CMAKE_BINARY_DIR}/zephyr/edt.pickle
        -DFORTE_ZEPHYR_BOARD=${BOARD}
        "-DFORTE_ZEPHYR_FBT_OUTPUT_DIR=${FORTE_ZEPHYR_FBT_OUTPUT_DIR}"
        "-DFORTE_ZEPHYR_IO_FB_NAME=${FORTE_ZEPHYR_IO_FB_NAME}"
        -DFORTE_IO=ON
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR>
          COMMAND ${CMAKE_COMMAND} -P "${FORTE_COLLECT_SCRIPT}"
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS "${FORTE_MAIN_LIB}" "${FORTE_LD_FILE}"
)

# Ensure forte_external finishes building and generating forte_libs.ld before 'app' links
add_dependencies(app forte_external)

# Include FORTE source and generated headers for main.cpp
target_include_directories(app PRIVATE
    "${FORTE_SOURCE_DIR}/core/include"
    "${FORTE_SOURCE_DIR}/core/arch/common/include"
    "${FORTE_SOURCE_DIR}/core/arch/zephyr/include"
    "${FORTE_SOURCE_DIR}/modules/zephyr/handle"
    "${FORTE_SOURCE_DIR}/modules/zephyr/handle"
    "${FORTE_BINARY_DIR}/core/include"
    "${FORTE_BINARY_DIR}/include"
    "${FORTE_BINARY_DIR}/core/src_gen"
)

# Pass the generated linker script fragment inside an atomic --whole-archive group
target_link_libraries(app PRIVATE
    "-Wl,--whole-archive,${FORTE_LD_FILE},--no-whole-archive"
)
set_property(GLOBAL APPEND PROPERTY ZEPHYR_FINAL_LINK_DEPENDS "${FORTE_LD_FILE}")
foreach(zephyr_exe IN ITEMS zephyr_pre0 zephyr_final)
    if(TARGET ${zephyr_exe})
        set_property(TARGET ${zephyr_exe} APPEND PROPERTY LINK_DEPENDS "${FORTE_LD_FILE}")
    endif()
endforeach()
```

In your app's `prj.conf`, turn on the required C++ support and necessary Zephyr configuration:

```ini
# C++ & Full Standard Library Support
CONFIG_CPP=y
CONFIG_STD_CPP20=y
CONFIG_REQUIRES_FULL_LIBCPP=y
CONFIG_GLIBCXX_LIBCPP=y
CONFIG_CPP_EXCEPTIONS=n
CONFIG_CPP_RTTI=n

# POSIX Compatibility Layer (used by FORTE threading, mutexes, and sockets)
CONFIG_POSIX_API=y
CONFIG_POSIX_C_LIB_EXT=y
CONFIG_EVENTFD=y

# Dynamic thread creation for 4diac FORTE (default max is 5; FORTE + I/O + resources need ~8+)
CONFIG_DYNAMIC_THREAD=y
CONFIG_DYNAMIC_THREAD_ALLOC=y
CONFIG_POSIX_THREAD_THREADS_MAX=16

CONFIG_INIT_STACKS=y
CONFIG_THREAD_STACK_INFO=y

# Shared Stack & Network Buffer Sizing
CONFIG_MAIN_STACK_SIZE=1536
CONFIG_SYSTEM_WORKQUEUE_STACK_SIZE=2048
CONFIG_NET_RX_STACK_SIZE=2048
CONFIG_NET_TX_STACK_SIZE=1536
CONFIG_NET_MGMT_EVENT_STACK_SIZE=1536

CONFIG_NET_PKT_RX_COUNT=12
CONFIG_NET_PKT_TX_COUNT=6
CONFIG_NET_BUF_RX_COUNT=24
CONFIG_NET_BUF_TX_COUNT=24

# Core IPv4 Networking (Required for 4diac IDE deployment and monitoring over TCP port 61499)
CONFIG_NETWORKING=y
CONFIG_NET_IPV6=n
CONFIG_NET_IPV4=y
CONFIG_NET_TCP=y
CONFIG_NET_UDP=y
CONFIG_NET_ARP=y
CONFIG_NET_SOCKETS=y
CONFIG_NET_PROMISCUOUS_MODE=n

CONFIG_NET_MAX_CONN=8
CONFIG_NET_CONTEXT_RCVTIMEO=y
CONFIG_ZVFS_OPEN_MAX=16
CONFIG_ZVFS_POLL_MAX=16
CONFIG_NET_MAX_CONTEXTS=8

CONFIG_NET_DHCPV4=y
CONFIG_NET_DHCPV4_OPTION_CALLBACKS=y
CONFIG_DNS_RESOLVER=n

# TCP keepalive for unattended operation (reap dead/half-open peers automatically)
CONFIG_NET_TCP_KEEPALIVE=y
CONFIG_NET_TCP_KEEPALIVE_IDLE=10
CONFIG_NET_TCP_KEEPALIVE_INTVL=2
CONFIG_NET_TCP_KEEPALIVE_CNT=3

CONFIG_ENTROPY_GENERATOR=y

CONFIG_NET_CONNECTION_MANAGER=n
CONFIG_REBOOT=y

# Memory Allocation Split (dynamic pthread stacks use board-sized CONFIG_HEAP_MEM_POOL_SIZE;
# all remaining SRAM is claimed automatically for C/C++ malloc/new, FORTE FBs & IDE monitor XML)
CONFIG_COMMON_LIBC_MALLOC_ARENA_SIZE=-1
# CONFIG_HEAP_MEM_POOL_SIZE=65536  # Set per board in boards/*.conf (e.g. 24 KB - 96 KB)

# Console Logging
CONFIG_PRINTK=y
CONFIG_BOOT_BANNER=y
CONFIG_LOG=y
CONFIG_LOG_MODE_MINIMAL=n
CONFIG_LOG_MODE_IMMEDIATE=y
CONFIG_LOG_BACKEND_UART=y

# LittleFS Boot-File Storage (/lfs1/forte.fboot)
CONFIG_FLASH=y
CONFIG_FLASH_MAP=y
CONFIG_FILE_SYSTEM=y
CONFIG_FILE_SYSTEM_LITTLEFS=y
CONFIG_FILE_SYSTEM_SHELL=n

# IO & Task Watchdog drivers (board-specific options such as CONFIG_ADC_ASYNC go in boards/*.conf)
CONFIG_GPIO=y
CONFIG_ADC=y
CONFIG_PWM=y
CONFIG_PINCTRL_DYNAMIC=y
CONFIG_WATCHDOG=y
CONFIG_TASK_WDT=y
CONFIG_TASK_WDT_CHANNELS=8
CONFIG_TASK_WDT_HW_FALLBACK=y
CONFIG_TASK_WDT_HW_FALLBACK_DELAY=2000
# Note: ESP32, ESP32-C3, and i.MX RT1062 (Teensy 4.1) watchdogs start disabled at reset.
# Only enable CONFIG_WDT_DISABLE_AT_BOOT=y in boards/*.conf for SoCs that auto-start WDT at reset.
```

In your app's `src/main.cpp`, initialize networking (e.g., DHCPv4) and launch the FORTE runtime on a dedicated thread:

```cpp
#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/dhcpv4.h>
#include <zephyr/logging/log.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/reboot.h>

#include "forte/forteinstance.h"
#include "forte/arch/forte_architecture.h"
#include "safe_io_handle.h"

LOG_MODULE_REGISTER(forte_app, LOG_LEVEL_INF);

#ifndef K_FP_REGS
#define K_FP_REGS 0
#endif

static forte::C4diacFORTEInstance g4diacForteInstance;

static void forte_thread_fn(void *, void *, void *) {
    char progName[] = "forte";
    char *argv[] = { progName };
    if (auto result = forte::arch::CForteArchitecture::initialize(ARRAY_SIZE(argv), argv); result != 0) {
        LOG_ERR("Failed to initialize FORTE architecture: %d", result);
        return;
    }

    // Loads /lfs1/forte.fboot if present and binds 0.0.0.0:61499 for 4diac IDE
    if (!g4diacForteInstance.startupNewDevice("0.0.0.0:61499")) {
        LOG_ERR("Failed to start FORTE instance");
        forte::arch::CForteArchitecture::deinitialize();
        return;
    }

    g4diacForteInstance.awaitDeviceShutdown();
    forte::arch::CForteArchitecture::deinitialize();
}

extern "C" void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf) {
    ARG_UNUSED(reason);
    ARG_UNUSED(esf);
    forte::io::SafeIOHandle::forceAllSafe();
    LOG_PANIC();
    sys_reboot(SYS_REBOOT_COLD);
}

extern "C" void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf) {
    ARG_UNUSED(reason);
    ARG_UNUSED(esf);
    forte::io::SafeIOHandle::forceAllSafe();
    LOG_PANIC();
    sys_reboot(SYS_REBOOT_COLD);
}

extern "C" int main(void) {
    const size_t stackSize = 4096;
    k_thread_stack_t *stack = k_thread_stack_alloc(stackSize, 0);
    if (stack == nullptr) {
        LOG_ERR("Failed to allocate FORTE thread stack");
        return -ENOMEM;
    }
    auto *thread = static_cast<struct k_thread *>(k_malloc(sizeof(struct k_thread)));
    if (thread == nullptr) {
        LOG_ERR("Failed to allocate FORTE k_thread struct");
        k_thread_stack_free(stack);
        return -ENOMEM;
    }
    k_thread_create(thread, stack, stackSize, forte_thread_fn, nullptr, nullptr, nullptr, 10, K_FP_REGS, K_NO_WAIT);

    net_if_foreach([](struct net_if *iface, void *) { net_dhcpv4_start(iface); }, nullptr);
    return 0;
}
```

### Generated `ZephyrIO` Function Block Type (`.fbt`)

When `FORTE_MODULE_ZEPHYR=ON` is enabled, the build automatically inspects the target board's compiled Zephyr devicetree (`edt.pickle`) and generates a board-specific IEC 61499 Function Block Type definition alongside the C++ I/O descriptors:

```text
<forte-build-dir>/modules/zephyr/generated/ZephyrIO_<BOARD>.fbt
```

* **Standalone FORTE CMake build:** `<forte-build-dir>` is your CMake binary directory (`CMAKE_BINARY_DIR`).
* **Embedded inside a Zephyr `west build` via CMake `ExternalProject`:** `<forte-build-dir>` is the `ExternalProject` `BINARY_DIR` configured by the Zephyr application (for example, `<west-build-dir>/<app-dir-name>/forte-build` with `--sysbuild`, or `<west-build-dir>/forte-build` without `--sysbuild`).
* **Custom output path or type name:** Pass `-DFORTE_ZEPHYR_FBT_OUTPUT_DIR=<dir>` to write the `.fbt` directly into your 4diac IDE project's `Type Library` directory, or `-DFORTE_ZEPHYR_IO_FB_NAME=<name>` to override the generated type name.

Import or copy this generated file into your 4diac IDE project's Type Library (package `eclipse4diac::io::zephyr`) to wire the board's discovered GPIO, ADC, PWM, LED-strip, and QDEC channels in `IO_CONFIG_RES`.
