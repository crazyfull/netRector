
cmake_minimum_required(VERSION 3.16)

project(netRector
    VERSION 1.0.0
    DESCRIPTION "Asynchronous epoll TCP/UDP/TLS networking library with a Yamux multiplexer"
    LANGUAGES C CXX
)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "netRector currently supports Linux only")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# help
# cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
# cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DNETRECTOR_BUILD_EXAMPLE=OFF -DNETRECTOR_ENABLE_TLS=ON -DNETRECTOR_STATIC=ON
# cmake --build build -j"$(nproc)"

# Static library output
add_library(netRector STATIC
    src/clsBufferPool.cpp
    src/clsDNSLookup.cpp
    src/clsEpollReactor.cpp
    src/clsIntrusiveList.cpp
    src/clsListener.cpp
    src/clsLog.cpp
    src/clsUDPSocket.cpp
    src/clsMultiplexedTunnel.cpp
    src/clsSendQueue.cpp
    src/clsServer.cpp
    src/clsSocketList.cpp
    src/clsTCPSocket.cpp
    src/clsTLSContext.cpp
    src/clsTimer.cpp
    src/clsTimerManager.cpp
    src/tlsf.c
)

set(NETRECTOR_PUBLIC_HEADERS
    src/clsBufferPool.h
    src/clsDNSLookup.h
    src/clsEpollReactor.h
    src/clsIntrusiveList.h
    src/clsListener.h
    src/clsLog.h
    src/clsMultiplexedTunnel.h
    src/clsSendQueue.h
    src/clsServer.h
    src/clsSocketList.h
    src/clsTCPSocket.h
    src/clsNetStats.h
    src/clsTLSContext.h
    src/clsTimer.h
    src/clsTimerManager.h
    src/clsUDPSocket.h
    src/tlsf.h
    src/clsReactorObject.h
    src/epoll.h
    src/SocketContext.h
    src/clsGCList.h
    src/constants.h
)

add_custom_command(TARGET netRector POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "${CMAKE_BINARY_DIR}/include"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${NETRECTOR_PUBLIC_HEADERS}
            "${CMAKE_BINARY_DIR}/include"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Copying netRector public headers"
)

# Public headers
target_include_directories(netRector
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:include>
)

# BoringSSL (optional): TLS support is compiled in only when BoringSSL is found.
#   -DBORINGSSL_DIR=... or env BORINGSSL_DIR, default libs/boringssl
#   (scripts/build_boringssl.sh creates libs/boringssl/{include,lib}).
#   -DNETRECTOR_ENABLE_TLS=OFF skips the search and builds without TLS.
# Without BoringSSL everything else works; TLSContext::createServer/createClient return nullptr
# and TCPSocket::enableTLS() returns false.
option(NETRECTOR_ENABLE_TLS "Enable TLS when BoringSSL is found" ON)
set(BORINGSSL_DIR "" CACHE PATH "BoringSSL prefix (include/ and lib/ or libssl.a directly inside)")
# For a non-standard layout (headers and libraries in unrelated directories) set these two instead:
#   -DBORINGSSL_INCLUDE_DIR=/path/to/include  (the directory that contains openssl/ssl.h)
#   -DBORINGSSL_LIB_DIR=/path/to/libs         (the directory that contains libssl.a and libcrypto.a)
set(BORINGSSL_INCLUDE_DIR "" CACHE PATH "BoringSSL headers directory (contains openssl/ssl.h)")
set(BORINGSSL_LIB_DIR "" CACHE PATH "BoringSSL libraries directory (contains libssl.a, libcrypto.a)")
set(NETRECTOR_HAS_TLS OFF)

if(NETRECTOR_ENABLE_TLS)
    if(NOT BORINGSSL_DIR AND DEFINED ENV{BORINGSSL_DIR})
        set(BORINGSSL_DIR "$ENV{BORINGSSL_DIR}")
    endif()
    if(NOT BORINGSSL_DIR)
        set(BORINGSSL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/boringssl")
    endif()

    if(NOT BORINGSSL_INCLUDE_DIR)
        set(BORINGSSL_INCLUDE_DIR "${BORINGSSL_DIR}/include")
    endif()
    set(_bssl_lib_paths "${BORINGSSL_DIR}")
    if(BORINGSSL_LIB_DIR)
        set(_bssl_lib_paths "${BORINGSSL_LIB_DIR}")
    endif()

    find_library(BORINGSSL_SSL
        NAMES ssl
        PATHS ${_bssl_lib_paths}
        PATH_SUFFIXES lib
        NO_DEFAULT_PATH
    )
    find_library(BORINGSSL_CRYPTO
        NAMES crypto
        PATHS ${_bssl_lib_paths}
        PATH_SUFFIXES lib
        NO_DEFAULT_PATH
    )

    if(BORINGSSL_SSL AND BORINGSSL_CRYPTO AND EXISTS "${BORINGSSL_INCLUDE_DIR}/openssl/ssl.h")
        # The customized BoringSSL (scripts/patch_boringssl.sh) has SSL_set_record_protocol_version and
        # TLS_CL_VERSION, a stock one has not. Detect it with a declaration check (also works when
        # cross-compiling); a stock BoringSSL simply skips the record-version customization.
        include(CheckCXXSourceCompiles)
        set(_saved_required_includes ${CMAKE_REQUIRED_INCLUDES})
        set(_saved_try_type ${CMAKE_TRY_COMPILE_TARGET_TYPE})
        set(CMAKE_REQUIRED_INCLUDES ${BORINGSSL_INCLUDE_DIR})
        set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
        check_cxx_source_compiles("
            #include <openssl/ssl.h>
            void f(SSL* ssl) { SSL_set_record_protocol_version(ssl, TLS_CL_VERSION); }
            int main() { return 0; }" NETRECTOR_BSSL_RECORD_VERSION)
        set(CMAKE_REQUIRED_INCLUDES ${_saved_required_includes})
        set(CMAKE_TRY_COMPILE_TARGET_TYPE ${_saved_try_type})
        set(NETRECTOR_HAS_TLS ON)
    else()
        message(WARNING "BoringSSL not found (include='${BORINGSSL_INCLUDE_DIR}', ssl='${BORINGSSL_SSL}', "
                        "crypto='${BORINGSSL_CRYPTO}'): building WITHOUT TLS "
                        "(pass -DBORINGSSL_DIR=... or -DBORINGSSL_INCLUDE_DIR=... -DBORINGSSL_LIB_DIR=...)")
    endif()
endif()

if(NETRECTOR_HAS_TLS)
    message(STATUS "netRector: TLS enabled (BoringSSL: ${BORINGSSL_SSL})")
    target_compile_definitions(netRector PUBLIC NETRECTOR_HAS_TLS=1)
    if(NETRECTOR_BSSL_RECORD_VERSION)
        target_compile_definitions(netRector PUBLIC NETRECTOR_BSSL_RECORD_VERSION=1)
    else()
        message(STATUS "netRector: stock BoringSSL (no SSL_set_record_protocol_version), the record-version customization is skipped")
    endif()
    target_include_directories(netRector PUBLIC "${BORINGSSL_INCLUDE_DIR}")
    target_link_libraries(netRector PUBLIC "${BORINGSSL_SSL}" "${BORINGSSL_CRYPTO}")
else()
    message(STATUS "netRector: TLS disabled")
endif()

# System dependencies
find_package(Threads REQUIRED)

target_link_libraries(netRector
    PUBLIC
        Threads::Threads
        ${CMAKE_DL_LIBS}
)

# Warnings
target_compile_options(netRector
    PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra>
)

# Archive output name: libnetRector.a
set_target_properties(netRector PROPERTIES
    OUTPUT_NAME netRector
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)

# Example/test application (example/main.cpp): SOCKS5-over-Yamux tunnel, HTTP bench server, UDP echo.
# Built as build/netRector, which tests/ and bench/ expect.
# Default ON when netRector is the top-level project, OFF when used via add_subdirectory().
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(NETRECTOR_EXAMPLE_DEFAULT ON)
else()
    set(NETRECTOR_EXAMPLE_DEFAULT OFF)
endif()
option(NETRECTOR_BUILD_EXAMPLE "Build the example application (build/netRector)" ${NETRECTOR_EXAMPLE_DEFAULT})
option(NETRECTOR_STATIC "Link the example application fully static (release binaries)" OFF)

if(NETRECTOR_BUILD_EXAMPLE)
    add_executable(netRector_example example/main.cpp)

    target_include_directories(netRector_example
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/example"
    )

    target_link_libraries(netRector_example
        PRIVATE
            netRector
    )

    set_target_properties(netRector_example PROPERTIES
        OUTPUT_NAME netRector
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    )

    if(NETRECTOR_STATIC)
        target_link_options(netRector_example PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()
