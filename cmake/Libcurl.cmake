option(AGENTHUB_USE_SYSTEM_CURL "Use an installed libcurl instead of building the pinned release" OFF)
if(AGENTHUB_USE_SYSTEM_CURL)
    find_package(CURL 8.6 REQUIRED)
    return()
endif()

include(FetchContent)
# 将 curl 的通用构建选项限制在子项目内。
function(agenthub_add_curl)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_STATIC_LIBS ON)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    # 静态链接时连 curl 的公共 C 符号也留在 agenthub 内部。
    set(CMAKE_C_VISIBILITY_PRESET hidden)
    set(CURL_HIDDEN_SYMBOLS OFF)
    set(BUILD_CURL_EXE OFF)
    set(BUILD_TESTING OFF)
    set(BUILD_LIBCURL_DOCS OFF)
    set(BUILD_MISC_DOCS OFF)
    set(ENABLE_CURL_MANUAL OFF)
    set(CURL_DISABLE_INSTALL ON)
    set(CURL_DISABLE_WEBSOCKETS OFF)
    set(CURL_USE_LIBPSL OFF)
    set(CURL_USE_LIBSSH2 OFF)
    set(CURL_DISABLE_LDAP ON)
    if(WIN32)
        set(CURL_USE_SCHANNEL ON)
    else()
        set(CURL_USE_OPENSSL ON)
        if(APPLE)
            set(USE_APPLE_SECTRUST ON)
            # 优先使用静态依赖，避免发布的 dylib 绑定本机 Homebrew 路径。
            list(PREPEND CMAKE_FIND_LIBRARY_SUFFIXES ".a")
        elseif(CMAKE_CROSSCOMPILING)
            set(CURL_CA_FALLBACK ON CACHE BOOL "Use the target OpenSSL CA store")
        endif()
    endif()

    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    FetchContent_Declare(curl
        URL https://curl.se/download/curl-8.24.0.tar.xz
        TLS_VERIFY TRUE
        URL_HASH SHA256=fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174
    )
    FetchContent_MakeAvailable(curl)
    configure_file("${curl_SOURCE_DIR}/COPYING" "${CMAKE_CURRENT_BINARY_DIR}/curl-LICENSE.txt" COPYONLY)
endfunction()

agenthub_add_curl()
